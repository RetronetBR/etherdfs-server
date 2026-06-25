# etherdfs-server

EtherDFS Linux server 0.9.1. The original project was migrated from
SourceForge and is distributed under the MIT License.

_Copyright © 2017, 2018 Mateusz Viste_

_Modifications © 2026 Mário Nunes (retronet.com.br)_

### Maintained fork

This repository is a maintained community fork of the original EtherDFS Linux
server, whose last published server release dates from 2018. Development of
this fork continues at:

https://github.com/RetronetBR/etherdfs-server

The original EtherDFS project page is retained as the upstream reference:
https://mateusz.fr/etherdfs/

### EtherDFS - The Ethernet DOS File System

EtherDFS is a client/server filesystem that allows a modern Linux host (the server) to easily share files with an old PC running DOS. The client is a __TSR for DOS__, also [available on Github](https://github.com/BrianHoldsworth/etherdfs-client). The basic functionality is to map a drive from the server to a local DOS drive letter, using raw Ethernet frames to communicate. It can be used in place of obsolete DOS-to-DOS file sharing applications like [Laplink](https://books.google.com/books?id=kggOZ4-YEKUC&pg=PA92#v=onepage&q&f=false).

Version 0.9.1 is the version of this server fork; it is independent of the DOS
client's version number. It remains compatible with EtherDFS protocol version
2 and existing clients.

### Changes in 0.9.1

- Removes GCC warnings caused by overlapping `select()` descriptor sets and a
  potentially truncated basename copy.

### Changes in 0.9.0

- Resolves DOS paths case-insensitively on case-sensitive, non-FAT Linux
  filesystems.
- Applies case-insensitive path handling to file lookup, creation, deletion,
  rename, attributes, and directory operations.
- Maps the DOS read-only attribute to the POSIX owner-write permission on
  non-FAT filesystems.
- Preserves the permissions selected by the process umask for files and
  directories created by DOS clients.

### Server Build

The server code for EtherDFS contained in this repository has few dependencies and should be able to build in most Linux environments with `gcc`. Build with the included Makefile by running `make` in the cloned GitHub directory.

### Server Usage

The server needs to be run with root privileges in order to directly access the Ethernet interface. You simply specify the name of the interface and one or more directories that will be mapped to drive letters on the DOS/client side.
```sh
sudo ./ethersrv-linux eth0 /mnt/c_drive /mnt/d_drive
```

The order of the directories correspond to the server's notion of what the drive letter default should be on the client side. However, the client is free to specify the actual drive letters that are used for each of these server directories. This mapping is specified when launching the client.

Version 0.9.0 supports case-insensitive DOS path access and read-only attribute
mapping on non-FAT filesystems. FAT remains the closest match for DOS
semantics; non-FAT filesystems cannot represent every DOS attribute exactly.

Raw disk images of FAT partitions can also be used easily via the Linux `loop device`.
```sh
mount -t msdos -o loop,uid={your_uid},gid={your_gid} fat_disk.img /mnt/c_drive
```
Using a mount command like this, you can copy whatever disk contents you need into your disk image, then share that disk image to the DOS client with maximal compatibility. Many DOS applications will run fine and at reasonable speed from the shared/mapped drive.

### Local scripts and systemd

This repository includes two small local helpers at the top level:

- `start.sh` starts `ethersrv-linux` in the background and stores a PID file in `/tmp/ethersrv-linux.pid`.
- `stop.sh` stops the running instance using that PID file, with a fallback to `pkill`.

It also includes systemd assets under `systemd/`:

- `systemd/ethersrv-linux.service`
- `systemd/ethersrv-linux-start`
- `systemd/ethersrv-linux-stop`

The service file expects the wrappers to be installed as `/usr/local/libexec/ethersrv-linux-start` and `/usr/local/libexec/ethersrv-linux-stop`. A typical install flow is:

```sh
sudo install -m 0755 ethersrv-linux /usr/local/bin/ethersrv-linux
sudo install -m 0755 systemd/ethersrv-linux-start /usr/local/libexec/ethersrv-linux-start
sudo install -m 0755 systemd/ethersrv-linux-stop /usr/local/libexec/ethersrv-linux-stop
sudo install -m 0644 systemd/ethersrv-linux.service /etc/systemd/system/ethersrv-linux.service
sudo systemctl daemon-reload
sudo systemctl enable --now ethersrv-linux
```

Set `/etc/default/ethersrv-linux` with values such as:

```sh
ETHERSRV_IFACE=eth0
ETHERSRV_ROOTS="/mnt/c_drive /mnt/d_drive"
ETHERSRV_BIN=/usr/local/bin/ethersrv-linux
ETHERSRV_PIDFILE=/run/ethersrv-linux.pid
```

You can also use `start.sh` and `stop.sh` directly for local testing.
