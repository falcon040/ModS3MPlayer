#define VERSION_MAJOR   0
#define VERSION_MINOR   1

/* 8 bit */
typedef signed char i7;		/* used for signed or unsigned 7bit values */
typedef unsigned char u8;
/* 16 bit */
typedef signed short i15;	/* used for signed or unsigned 15bit values */
typedef unsigned short u16;
/* >=16 bit */
typedef signed int i15x;
typedef unsigned int u16x;
/* 32 bit */
typedef signed int i31;
typedef unsigned int u32;
/* >=32 bit */
typedef signed int i31x;
typedef unsigned int u32x;

#define MAX_OUTRATE	384000 /* 8 x 48 kHz maximum internal mixer rate */
#define MIN_TEMPO	32
#define DEF_OUTRATE	44100
#define DEF_TEMPO	125
#define DEF_SPEED	6
