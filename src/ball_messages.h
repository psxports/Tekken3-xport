#ifndef BALL_MESSAGES_H
#define BALL_MESSAGES_H

#include <stddef.h>

#include "xport.h"

enum
{
    BALL_MESSAGE_COUNT = 8,
    BALL_MESSAGE_TEXT_BYTES = 19
};

typedef union BALL_MESSAGE_POSITION
{
    uint32 packed;

    struct
    {
        uint16 x, y;
    };
} BALL_MESSAGE_POSITION;

typedef char BALL_MESSAGE_POSITION_LAYOUT[(sizeof(BALL_MESSAGE_POSITION) == 4 && offsetof(BALL_MESSAGE_POSITION, x) == 0 && offsetof(BALL_MESSAGE_POSITION, y) == 2) ? 1 : -1];

typedef struct BALL_MESSAGE
{
    struct BALL_MESSAGE *next;
    struct BALL_MESSAGE *prev;
    uint8 text[BALL_MESSAGE_TEXT_BYTES];
    BALL_MESSAGE_POSITION pos;
    uint8 style;
    uint8 font;
    uint8 lifetime;
    uint8 active;
} BALL_MESSAGE;

typedef struct BALL_MESSAGE_POOL
{
    BALL_MESSAGE nodes[BALL_MESSAGE_COUNT];
    BALL_MESSAGE *head;
    uint32 cursor;
} BALL_MESSAGE_POOL;

extern const uint8 ball_message_alert[2];

void ball_messages_reset(void);
void ball_messages_draw(uint32 preserve);
void ball_message_emit(const uint8 *text, const uint32 *pos, uint32 style, uint32 font, uint32 lifetime);
void ball_message_format_score(uint32 input, uint8 *output);

#endif
