/*
 * etherdudp - Retronet EtherDFS-over-UDP service skeleton
 *
 * This daemon is intentionally separate from ethersrv-linux.  The classic
 * server continues to handle raw Ethernet EtherDFS frames, while this file
 * starts a routed/IP-friendly UDP transport for future Retronet DOS clients.
 *
 * Current state:
 *   - parses a small Retronet UDP envelope
 *   - logs client MAC/session/endpoint
 *   - replies to HELLO and PING
 *   - marks EDFS_REQ as not implemented until the EtherDFS core is extracted
 *
 * Future state:
 *   - validate session_id + MAC through retronet-auth
 *   - resolve per-user/per-drive Linux roots
 *   - call a shared EtherDFS request processor extracted from ethersrv-linux.c
 */

#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <time.h>
#include <unistd.h>

#define PVER "0.1.0"

#define RTN_MAGIC_0 'R'
#define RTN_MAGIC_1 'E'
#define RTN_MAGIC_2 'D'
#define RTN_MAGIC_3 'F'
#define RTN_VERSION 1

#define RTN_TYPE_HELLO    1
#define RTN_TYPE_EDFS_REQ 2
#define RTN_TYPE_PING     3

#define RTN_TYPE_HELLO_OK  129
#define RTN_TYPE_EDFS_RESP 130
#define RTN_TYPE_PONG      131
#define RTN_TYPE_ERROR     255

#define RTN_HDR_LEN 24
#define RTN_MAX_PACKET 1600
#define RTN_MAX_PAYLOAD (RTN_MAX_PACKET - RTN_HDR_LEN)

struct rtn_packet_info {
  unsigned char version;
  unsigned char type;
  uint16_t flags;
  uint32_t session_id;
  uint32_t sequence;
  unsigned char client_mac[6];
  uint16_t payload_len;
  unsigned char *payload;
};

static uint16_t rd16le(const unsigned char *p) {
  return((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static uint32_t rd32le(const unsigned char *p) {
  return((uint32_t)p[0] |
         ((uint32_t)p[1] << 8) |
         ((uint32_t)p[2] << 16) |
         ((uint32_t)p[3] << 24));
}

static void wr16le(unsigned char *p, uint16_t v) {
  p[0] = (unsigned char)(v & 0xff);
  p[1] = (unsigned char)((v >> 8) & 0xff);
}

static void wr32le(unsigned char *p, uint32_t v) {
  p[0] = (unsigned char)(v & 0xff);
  p[1] = (unsigned char)((v >> 8) & 0xff);
  p[2] = (unsigned char)((v >> 16) & 0xff);
  p[3] = (unsigned char)((v >> 24) & 0xff);
}

static char *printmac(const unsigned char *b) {
  static char macbuf[18];
  sprintf(macbuf, "%02X:%02X:%02X:%02X:%02X:%02X",
          b[0], b[1], b[2], b[3], b[4], b[5]);
  return(macbuf);
}

static void help(void) {
  printf("etherdudp version " PVER "\n"
         "Retronet EtherDFS-over-UDP service skeleton\n"
         "\n"
         "usage: etherdudp [options] rootpath1 [rootpath2] ... [rootpathN]\n"
         "\n"
         "Options:\n"
         "  -f        Keep in foreground; accepted for symmetry with ethersrv-linux\n"
         "  -h        Display this information\n"
         "  -p PORT   UDP listen port; default is 4565\n"
         "\n"
         "This skeleton does not process DOS file requests yet. It only validates\n"
         "the Retronet UDP envelope and replies to HELLO/PING packets.\n");
}

static int parse_packet(unsigned char *buf, int len, struct rtn_packet_info *out) {
  if (len < RTN_HDR_LEN) return(-1);

  if ((buf[0] != RTN_MAGIC_0) || (buf[1] != RTN_MAGIC_1) ||
      (buf[2] != RTN_MAGIC_2) || (buf[3] != RTN_MAGIC_3)) {
    return(-2);
  }

  memset(out, 0, sizeof(*out));
  out->version = buf[4];
  out->type = buf[5];
  out->flags = rd16le(buf + 6);
  out->session_id = rd32le(buf + 8);
  out->sequence = rd32le(buf + 12);
  memcpy(out->client_mac, buf + 16, 6);
  out->payload_len = rd16le(buf + 22);

  if (out->version != RTN_VERSION) return(-3);
  if ((int)out->payload_len > (len - RTN_HDR_LEN)) return(-4);
  if (out->payload_len > RTN_MAX_PAYLOAD) return(-5);

  out->payload = buf + RTN_HDR_LEN;
  return(0);
}

static int build_packet(unsigned char *buf, unsigned char type,
                        const struct rtn_packet_info *req,
                        const unsigned char *payload, uint16_t payload_len) {
  if (payload_len > RTN_MAX_PAYLOAD) return(-1);

  buf[0] = RTN_MAGIC_0;
  buf[1] = RTN_MAGIC_1;
  buf[2] = RTN_MAGIC_2;
  buf[3] = RTN_MAGIC_3;
  buf[4] = RTN_VERSION;
  buf[5] = type;
  wr16le(buf + 6, 0);
  wr32le(buf + 8, req->session_id);
  wr32le(buf + 12, req->sequence);
  memcpy(buf + 16, req->client_mac, 6);
  wr16le(buf + 22, payload_len);

  if ((payload_len > 0) && (payload != NULL)) {
    memcpy(buf + RTN_HDR_LEN, payload, payload_len);
  }

  return(RTN_HDR_LEN + payload_len);
}

static uint32_t make_session_id(const struct sockaddr_in *peer,
                                const struct rtn_packet_info *req) {
  uint32_t ip;
  uint32_t sid;

  ip = ntohl(peer->sin_addr.s_addr);
  sid = (uint32_t)time(NULL);
  sid ^= ip;
  sid ^= ((uint32_t)ntohs(peer->sin_port) << 16);
  sid ^= req->sequence;
  sid ^= ((uint32_t)req->client_mac[4] << 8) | req->client_mac[5];

  if (sid == 0) sid = 1;
  return(sid);
}

static int send_error(int sock, const struct sockaddr_in *peer,
                      const struct rtn_packet_info *req, const char *msg) {
  unsigned char outbuf[RTN_MAX_PACKET];
  int outlen;

  outlen = build_packet(outbuf, RTN_TYPE_ERROR, req,
                        (const unsigned char *)msg, (uint16_t)strlen(msg));
  if (outlen < 0) return(-1);

  return(sendto(sock, outbuf, outlen, 0,
                (const struct sockaddr *)peer, sizeof(*peer)));
}

static int handle_packet(int sock, const struct sockaddr_in *peer,
                         struct rtn_packet_info *req, char **rootarray) {
  unsigned char outbuf[RTN_MAX_PACKET];
  const unsigned char *payload;
  uint16_t payload_len;
  int outlen;
  const char *msg;
  char peeraddr[64];

  rootarray = rootarray;
  snprintf(peeraddr, sizeof(peeraddr), "%s:%u",
           inet_ntoa(peer->sin_addr), (unsigned)ntohs(peer->sin_port));

  fprintf(stderr, "packet type=%u session=%lu seq=%lu mac=%s peer=%s payload=%u\n",
          (unsigned)req->type,
          (unsigned long)req->session_id,
          (unsigned long)req->sequence,
          printmac(req->client_mac), peeraddr,
          (unsigned)req->payload_len);

  if (req->type == RTN_TYPE_HELLO) {
    struct rtn_packet_info respinfo;

    respinfo = *req;
    if (respinfo.session_id == 0) {
      respinfo.session_id = make_session_id(peer, req);
    }

    msg = "HELLO_OK etherdudp skeleton";
    outlen = build_packet(outbuf, RTN_TYPE_HELLO_OK, &respinfo,
                          (const unsigned char *)msg, (uint16_t)strlen(msg));
    if (outlen < 0) return(-1);

    return(sendto(sock, outbuf, outlen, 0,
                  (const struct sockaddr *)peer, sizeof(*peer)));
  }

  if (req->type == RTN_TYPE_PING) {
    payload = req->payload;
    payload_len = req->payload_len;
    outlen = build_packet(outbuf, RTN_TYPE_PONG, req, payload, payload_len);
    if (outlen < 0) return(-1);

    return(sendto(sock, outbuf, outlen, 0,
                  (const struct sockaddr *)peer, sizeof(*peer)));
  }

  if (req->type == RTN_TYPE_EDFS_REQ) {
    return(send_error(sock, peer, req,
      "EDFS_REQ received, but EtherDFS core extraction is not implemented yet"));
  }

  return(send_error(sock, peer, req, "unknown packet type"));
}

static int udp_sock(uint16_t port) {
  int sockfd;
  int yes;
  struct sockaddr_in addr;

  sockfd = socket(AF_INET, SOCK_DGRAM, 0);
  if (sockfd == -1) return(-1);

  yes = 1;
  setsockopt(sockfd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));

  memset(&addr, 0, sizeof(addr));
  addr.sin_family = AF_INET;
  addr.sin_addr.s_addr = htonl(INADDR_ANY);
  addr.sin_port = htons(port);

  if (bind(sockfd, (struct sockaddr *)&addr, sizeof(addr)) != 0) {
    close(sockfd);
    return(-1);
  }

  return(sockfd);
}

int main(int argc, char **argv) {
  int opt;
  int sock;
  int len;
  int i;
  unsigned port;
  unsigned char buf[RTN_MAX_PACKET];
  struct sockaddr_in peer;
  socklen_t peersz;
  struct rtn_packet_info pkt;
  char *root[26];

  port = 4565;

  while ((opt = getopt(argc, argv, "fhp:")) != -1) {
    switch (opt) {
      case 'f':
        break;
      case 'h':
        help();
        return(0);
      case 'p':
        port = (unsigned)atoi(optarg);
        if ((port == 0) || (port > 65535)) {
          fprintf(stderr, "ERROR: invalid UDP port '%s'\n", optarg);
          return(1);
        }
        break;
      case '?':
        help();
        return(1);
    }
  }

  if (argc - optind < 1 || argc - optind > 24) {
    help();
    return(1);
  }

  for (i = 0; i < 26; i++) root[i] = NULL;
  for (i = 0; i < (argc - optind); i++) {
    root[i + 2] = argv[i + optind];
  }

  sock = udp_sock((uint16_t)port);
  if (sock == -1) {
    fprintf(stderr, "ERROR: failed to bind UDP socket on port %u: %s\n",
            port, strerror(errno));
    return(1);
  }

  printf("etherdudp listening on UDP port %u\n", port);
  for (i = 2; i < 26; i++) {
    if (root[i] == NULL) break;
    printf("Future drive %c: mapped to %s\n", 'A' + i, root[i]);
  }

  while (1) {
    peersz = sizeof(peer);
    len = recvfrom(sock, buf, sizeof(buf), 0,
                   (struct sockaddr *)&peer, &peersz);
    if (len < 0) {
      if (errno == EINTR) continue;
      fprintf(stderr, "recvfrom error: %s\n", strerror(errno));
      continue;
    }

    if (parse_packet(buf, len, &pkt) != 0) {
      fprintf(stderr, "ignored invalid Retronet UDP packet from %s:%u len=%d\n",
              inet_ntoa(peer.sin_addr), (unsigned)ntohs(peer.sin_port), len);
      continue;
    }

    if (handle_packet(sock, &peer, &pkt, root) < 0) {
      fprintf(stderr, "failed to send response to %s:%u: %s\n",
              inet_ntoa(peer.sin_addr), (unsigned)ntohs(peer.sin_port),
              strerror(errno));
    }
  }

  close(sock);
  return(0);
}
