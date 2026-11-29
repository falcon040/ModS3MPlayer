
CC    = gcc 
FLAGS = -Os -g -pipe -flto=16 -fprofile-use
CFLAGS= -I. -I../uadecore/include $(FLAGS)

OBJS1 = ../uadecore/unixatomic.o ../uadecore/uadeipc.o amifilemagic.o eagleplayer.o \
        unixwalkdir.o effects.o uadecontrol.o uadeconf.o \
        md5.o ../uadecore/ossupport.o songdb.o songinfo.o vplist.o support.o


all:	stage1

stage1:	$(OBJS1)
	gcc-ar rs uadecore.a $(OBJS1)

clean:	
	rm -f *.o *~ $(OBJS1)

