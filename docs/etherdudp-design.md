# Retronet EtherDFS-over-UDP service

This branch starts a separate Retronet UDP transport for EtherDFS. The goal is to keep the classic `ethersrv-linux` raw Ethernet server intact while we experiment with a routed/IP-friendly service for MS-DOS clients.

## Why a new daemon?

The existing server listens for raw Ethernet frames using EtherType `0xEDF5`. That is ideal on a LAN, bridge, QEMU TAP, or real Ethernet segment, but it does not cross ordinary routed IP networks.

The Retronet model is:

```text
MS-DOS RTNDFS client
  -> UDP/IP
  -> etherdudp
  -> EtherDFS filesystem core
  -> Linux directory
```

So the new service is not a VPN and not PPP. It is a small Retronet transport for EtherDFS requests.

## Why not ARP?

ARP maps IPv4 addresses to MAC addresses on a local Ethernet segment. In this design, the client already reaches the server over IP/UDP, so the server does not need to inject anything into ARP.

Instead, `etherdudp` keeps a Retronet session table:

```text
session_id | user/token | client_mac | udp_endpoint | allowed_drives
```

For the first skeleton, authentication is not implemented yet. The UDP daemon only understands a small HELLO/PING/EDFS_REQ envelope and prints the MAC/session details.

## Proposed UDP envelope

All multi-byte fields are little-endian in the current skeleton, matching the DOS/EtherDFS world and keeping the first client implementation simple.

```text
offset  size  field
0       4     magic: "REDF"
4       1     version: 1
5       1     type
6       2     flags
8       4     session_id
12      4     sequence
16      6     client_mac
22      2     payload_len
24      N     payload
```

Packet types:

```text
1     HELLO
2     EDFS_REQ
3     PING
129   HELLO_OK
130   EDFS_RESP
131   PONG
255   ERROR
```

## Current branch state

This branch intentionally contains only a readable skeleton:

- `etherdudp.c`: UDP listener, packet parser, session placeholder, HELLO/PING handling, and clear TODOs.
- `Makefile`: builds both `ethersrv-linux` and `etherdudp`.

The next development step is to extract the EtherDFS request processor from `ethersrv-linux.c` into a reusable core module:

```text
edfs_core.c
edfs_core.h
```

Then both servers can call the same logic:

```text
ethersrv-linux.c -> raw Ethernet EDF5 transport
etherdudp.c      -> UDP/IP Retronet transport
```

## Intended future flow

```text
1. DOS client gets IP using mTCP/Watt-32.
2. RTNLOGIN authenticates and receives a session_id.
3. RTNDFS mounts a DOS drive.
4. RTNDFS sends EtherDFS requests inside UDP REDF packets.
5. etherdudp validates session_id + MAC.
6. etherdudp resolves the Linux root path for the user and requested drive.
7. The shared EtherDFS core performs open/read/write/find/delete operations.
8. etherdudp sends the response back through UDP.
```

## Initial test

Build:

```sh
make
```

Run the UDP skeleton:

```sh
./etherdudp -f -p 4565 /srv/retronet/users/demo
```

At this point it is only a transport skeleton. It will not mount a DOS drive until the DOS client and shared EtherDFS core are implemented.
