#include <string.h>

#include "ball_messages.h"
#include "game_functions.h"
#include "psx_gpu.h"
#include "hd.h"

static BALL_MESSAGE_POOL ball_messages;

typedef struct BALL_MESSAGE_PRESENTATION
{
    float x, y, previous_y;
    uint16 origin_y;
    uint8 valid;
} BALL_MESSAGE_PRESENTATION;

static BALL_MESSAGE_PRESENTATION ball_message_presentation[BALL_MESSAGE_COUNT];

static const uint8 ball_message_prefix[11] = "%p%c%f%H%V";

const uint8 ball_message_alert[2] = {33, 0};

void ball_messages_reset(void)
{
    sint32 idx;
    FUNCTION_MARKER(0x800B3E58, "SLUS_004.02-BNS-logical-03");
    for (idx = BALL_MESSAGE_COUNT - 1; idx >= 0; --idx)
        ball_messages.nodes[idx].active = 0;
    memset(ball_message_presentation, 0, sizeof(ball_message_presentation));
    ball_messages.cursor = 0;
    ball_messages.head = NULL;
}

static void ball_message_remove(BALL_MESSAGE *node)
{
    BALL_MESSAGE *prev;
    BALL_MESSAGE *next;
    FUNCTION_MARKER(0x800B4174, "SLUS_004.02-BNS-logical-03");
    prev = node->prev;
    node->active = 0;
    if (!prev)
    {
        next = node->next;
        ball_messages.head = next;
        if (next)
            next->prev = NULL;
        return;
    }
    prev->next = node->next;
    next = node->next;
    if (next)
        next->prev = node->prev;
}

void ball_messages_draw(uint32 preserve)
{
    BALL_MESSAGE *node;
    uint32 first;
    uint32 second;
    uint32 remaining;
    uint32 y_word;
    sint32 x;
    sint32 y;
    FUNCTION_MARKER(0x800B3E8C, "SLUS_004.02-BNS-logical-03");
    node = ball_messages.head;
    while (node)
    {
        if (!preserve && !node->lifetime)
        {
            ball_message_remove(node);
        }
        else
        {
            first = node->style;
            second = node->font;
            x = (sint16)node->pos.x;
            y = (sint16)node->pos.y;
            BALL_MESSAGE_PRESENTATION *presentation = &ball_message_presentation[node - ball_messages.nodes];
            float native_y = presentation->y + (sint16)(node->pos.y - presentation->origin_y);
            float motion_y = !preserve && presentation->valid ? presentation->previous_y - native_y : 0.0f;

            hd_ui_text_offset(presentation->x - x, native_y - y, motion_y);
            text_render_native(node->text, (uint32)0, first, second, (uint32)x, (uint32)y);
            hd_ui_text_offset(0.0f, 0.0f, 0.0f);
            presentation->previous_y = native_y;
            presentation->valid = 1;
            if (!preserve)
            {
                y_word = node->pos.y;
                remaining = node->lifetime;
                --y_word;
                --remaining;
                node->pos.y = (uint16)y_word;
                node->lifetime = (uint8)remaining;
            }
        }
        node = node->next;
    }
}

void ball_message_emit(const uint8 *text, const uint32 *pos, uint32 style, uint32 font, uint32 lifetime)
{
    MATRIX matrix = psx_identity_matrix;
    SVECTOR origin = {0, 0, 0, 0};
    uint32 next;
    BALL_MESSAGE *slot;
    uint8 *dst;
    uint32 len;
    uint32 byte;
    uint32 scr;
    uint32 x;
    uint32 y;
    BALL_MESSAGE *prev;
    FUNCTION_MARKER(0x800B3F98, "SLUS_004.02-BNS-logical-03");
    next = ball_messages.cursor + 1;
    next = ((sint32)next % BALL_MESSAGE_COUNT);
    ball_messages.cursor = next;
    slot = &ball_messages.nodes[next];
    byte = slot->active;
    if (byte)
        return;
    memcpy(slot->text, ball_message_prefix, sizeof(ball_message_prefix));
    dst = slot->text + sizeof(ball_message_prefix) - 1;
    len = 0;
    do
    {
        byte = *text++;
        *dst++ = (uint8)byte;
        if (byte)
            ++len;
    } while (byte);
    // define the message transform before composing its position
    matrix.t[0] = pos[0];
    matrix.t[1] = pos[1];
    matrix.t[2] = pos[2];
    actor_render_set_composed_gte_matrix(&camera_state.matrix.data, &matrix);
    geometry_project_point_quarter_depth(&origin, &scr);
    slot->pos.packed = scr;
    switch (font & 255)
    {
        case 0:
            x = slot->pos.x - len * 5;
            y = slot->pos.y - 8;
            break;
        case 1:
            x = slot->pos.x - len * 7;
            y = slot->pos.y - 12;
            break;
        case 2:
            x = slot->pos.x - len * 12;
            y = slot->pos.y - 20;
            break;
        default:
            x = 0;
            y = 0;
            break;
    }
    if ((font & 255) <= 2)
    {
        slot->pos.x = (uint16)x;
        slot->pos.y = (uint16)y;
    }
    // retain the creation-time float anchor while original logic owns screen drift
    BALL_MESSAGE_PRESENTATION *presentation = &ball_message_presentation[next];
    float transformed[3];
    sint32 center_x, center_y;

    for (uint32 row = 0; row < 3; ++row)
    {
        transformed[row] = (float)camera_state.matrix.data.t[row];
        for (uint32 column = 0; column < 3; ++column)
            transformed[row] += (float)camera_state.matrix.data.m[row][column] * (sint32)pos[column] / 4096.0f;
    }
    ReadGeomOffset(&center_x, &center_y);
    float focal = (float)ReadGeomScreen();
    float scale = transformed[2] <= focal * 0.5f ? 2.0f : focal / transformed[2];
    static const float half_width[3] = {5.0f, 7.0f, 12.0f}, half_height[3] = {8.0f, 12.0f, 20.0f};

    presentation->x = center_x + transformed[0] * scale;
    presentation->y = center_y + transformed[1] * scale;
    if ((font & 255) <= 2)
    {
        presentation->x -= len * half_width[font & 255];
        presentation->y -= half_height[font & 255];
    }
    presentation->origin_y = slot->pos.y;
    presentation->previous_y = presentation->y;
    presentation->valid = 0;
    slot->font = (uint8)font;
    slot->style = (uint8)style;
    slot->lifetime = (uint8)lifetime;
    slot->active = (uint8)1;
    prev = ball_messages.head;
    slot->prev = NULL;
    slot->next = prev;
    if (prev)
        prev->prev = slot;
    ball_messages.head = slot;
    return;
}

void ball_message_format_score(uint32 input, uint8 *output)
{
    uint32 packed;
    uint32 result;
    uint32 shift;
    FUNCTION_MARKER(0x800B3DE0, "SLUS_004.02-BNS-logical-03");
    packed = text_pack_decimal(input);
    result = text_count_hex_digits(packed);
    result = result ? result - 1 : 0;
    shift = result << 2;
    while ((sint32)shift >= 0)
    {
        result = ((uint32)((sint32)packed >> (shift & 31)) & 15) + 48;
        *output = result;
        shift -= 4;
        ++output;
    }
    *output = 0;
    return;
}
