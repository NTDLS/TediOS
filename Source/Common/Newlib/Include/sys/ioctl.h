/*
    ioctl(), only for the size of the console. See Unix.cpp.
*/
#ifndef _TEDIOS_SYS_IOCTL_H_
#define _TEDIOS_SYS_IOCTL_H_

#ifdef __cplusplus
extern "C" {
#endif

#define TIOCGWINSZ	0x5413

struct winsize {
	unsigned short ws_row;
	unsigned short ws_col;
	unsigned short ws_xpixel;
	unsigned short ws_ypixel;
};

int ioctl(int __file, unsigned long __request, ...);

#ifdef __cplusplus
}
#endif

#endif
