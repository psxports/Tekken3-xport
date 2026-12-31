#ifndef MULTIPLAYER_H
#define MULTIPLAYER_H

#include "xport.h"

#if USE_NET
sint32 multiplayer_active(void);
uint32 multiplayer_mapped(uint32 side, uint32 mapped);
void multiplayer_open(void);
void multiplayer_close(void);
void multiplayer_end(void);
sint32 multiplayer_step(void);
sint32 multiplayer_input(uint16 *first, uint16 *second);
sint32 multiplayer_menu(uint32 keys, uint32 repeat);
sint32 multiplayer_visible(void);
void multiplayer_draw(void);
#else
    #define multiplayer_active() 0
    #define multiplayer_mapped(side, mapped) (mapped)
    #define multiplayer_open() ((void)0)
    #define multiplayer_close() ((void)0)
    #define multiplayer_end() ((void)0)
    #define multiplayer_step() 1
    #define multiplayer_input(first, second) 0
    #define multiplayer_menu(keys, repeat) 0
    #define multiplayer_visible() 0
    #define multiplayer_draw() ((void)0)
#endif

#endif
