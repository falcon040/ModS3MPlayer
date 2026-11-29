
CC    = gcc
FLAGS = -Os -s -pipe -flto=16 -fprofile-use
CFLAGS= -I. -I./include $(FLAGS)

OBJS1 = build68k.o
OBJS2 = cpudefs.o missing.o gencpu.o readcpu.o
OBJS3 = main.o newcpu.o memory.o custom.o cia.o audio.o compiler.o missing.o sd-sound.o md-support.o cfgfile.o fpp.o debug.o readcpu.o cpudefs.o uade.o \
	uadeipc.o unixatomic.o ossupport.o uademain.o sinctable.o text_scope.o

all:	stage1 stage2 stage3

stage1:	$(OBJS1)
	$(CC) $(FLAGS) -o build68k build68k.o
	./build68k <./table68k >cpudefs.c
	$(CC) $(CFLAGS)   -c -o cpudefs.o cpudefs.c

stage2: $(OBJS2)
	$(CC) $(FLAGS) -o gencpu $(OBJS2)
	./gencpu
	$(CC) $(CFLAGS)   -c -o cpustbl.o cpustbl.c
	$(CC) $(CFLAGS)   -c -o cpuemu.o cpuemu.c
	
stage3: $(OBJS3)
	$(CC) $(FLAGS) -lm -o uadecore $(OBJS3) cpuemu.o cpustbl.o 

clean:	
	rm -f *.o gencpu cpudefs.c cpuemu.c build68k cputmp.s cpustbl.c cputbl.h

install:
	mkdir -p /usr/lib/uade2
	cp uadecore /usr/lib/uade2/uadecore
