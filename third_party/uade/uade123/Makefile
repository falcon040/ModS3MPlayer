
CC    = gcc
FLAGS = -Os -s -pipe -flto=16 -fprofile-use
CFLAGS= -I. -I../common -I../uadecore/include $(FLAGS)

OBJS1 = uade123.o chrarray.o playlist.o playloop.o audio.o terminal.o


all:	stage1 


stage1:	$(OBJS1)
	$(CC) $(FLAGS) -lao -lm -o uade123 $(OBJS1) ../common/uadecore.a

clean:	
	rm -f *.o *~ $(OBJS1)

install:
	cp uade123 /usr/bin/uade123
