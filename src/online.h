#ifndef ONLINE_H
#define ONLINE_H

#include "xport.h"

#if USE_NET
sint32 online_active(void);
uint32 online_mapped(uint32 side, uint32 mapped);
void online_open(void);
void online_close(void);
void online_end(void);
sint32 online_step(void);
sint32 online_input(uint16 *first, uint16 *second);
sint32 online_menu(uint32 keys, uint32 repeat);
sint32 online_visible(void);
void online_draw(void);
#else
    #define online_active() 0
    #define online_mapped(side, mapped) (mapped)
    #define online_open() ((void)0)
    #define online_close() ((void)0)
    #define online_end() ((void)0)
    #define online_step() 1
    #define online_input(first, second) 0
    #define online_menu(keys, repeat) 0
    #define online_visible() 0
    #define online_draw() ((void)0)
#endif

#endif
