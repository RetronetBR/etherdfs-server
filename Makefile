#
# ethersrv-linux makefile for Linux (GCC)
# Maintained fork: https://github.com/RetronetBR/etherdfs-server
# Original project: https://mateusz.fr/etherdfs/
#
# Copyright (C) 2017, 2018 Mateusz Viste
#

CFLAGS = -O2 -Wall -std=gnu89 -pedantic -Wextra -s -Wno-long-long -Wno-variadic-macros -Wformat-security -D_FORTIFY_SOURCE=1

CC = gcc

all: ethersrv-linux etherdudp

ethersrv-linux: ethersrv-linux.c fs.c fs.h lock.c lock.h debug.h
	$(CC) ethersrv-linux.c fs.c lock.c -o ethersrv-linux $(CFLAGS)

etherdudp: etherdudp.c
	$(CC) etherdudp.c -o etherdudp $(CFLAGS)

clean:
	rm -f ethersrv-linux etherdudp *.o
