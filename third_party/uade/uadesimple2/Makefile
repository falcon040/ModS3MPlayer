
CC    = gcc
FLAGS = -Os -s -pipe -flto=16
CFLAGS= -I. -I../common -I../uadecore/include $(FLAGS)


OBJS1 = uadesimple2.o

all:	stage1 

stage1:	$(OBJS1)
	$(CC) $(FLAGS) -lao -lm -o uadesimple2 $(OBJS1) ../common/uadecore.a

clean:	
	rm -f *.o *~ $(OBJS1)

#install:
#	cp uadesimple /usr/bin/uadesimple
