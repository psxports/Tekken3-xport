#include "image_transfer.h"

typedef struct
{
    uint16 kind;
    PSX_RECT rect;
    const uint32 *pix;
    uint16 x, y;
} IMAGE_TRANSFER_COMMAND;

typedef struct
{
    IMAGE_TRANSFER_COMMAND commands[33];
    uint32 count;
} IMAGE_TRANSFER_QUEUE;

static IMAGE_TRANSFER_QUEUE image_transfers;

void image_transfer_initialize_state(void)
{
    image_transfers = (IMAGE_TRANSFER_QUEUE){0};
}

void image_transfer_reset(void)
{
    FUNCTION_MARKER(0x800294AC, "SLUS_004.02");
    image_transfers.count = 0;
    return;
}

void image_transfer_submit(void)
{
    IMAGE_TRANSFER_COMMAND *command = image_transfers.commands;
    uint32 kind;
    FUNCTION_MARKER(0x800294C8, "SLUS_004.02");
    image_transfers.commands[image_transfers.count].kind = 0;
    while ((kind = command->kind) != 0)
    {
        if (kind == 1)
        {
            PSX_RECT *rect = &command->rect;
            const uint32 *pix = command->pix;
            ++command;
            LoadImagePSX(rect, (uint32 *)pix);
        }
        else if (kind == 2)
        {
            PSX_RECT *rect = &command->rect;
            uint32 x = command->x;
            uint32 y = command->y;
            ++command;
            MoveImage(rect, (sint16)(uint16)x, (sint16)(uint16)y);
        }
        else if (kind == 3)
        {
            ClearImage2(&command->rect, 0, 0, 0);
            ++command;
        }
    }
    image_transfers.count = 0;
    return;
}

uint32 image_transfer_enqueue_upload(const PSX_RECT *rect, const uint32 *pix)
{
    uint32 count;
    IMAGE_TRANSFER_COMMAND *dst;
    uint32 component;
    FUNCTION_MARKER(0x80029348, "SLUS_004.02");
    count = image_transfers.count;
    if ((sint32)count >= 32)
        return 1;
    dst = &image_transfers.commands[count];
    dst->kind = 1;
    dst->pix = pix;
    component = (uint16)rect->x;
    dst->rect.x = (sint16)(uint16)component;
    component = (uint16)rect->y;
    dst->rect.y = (sint16)(uint16)component;
    component = (uint16)rect->w;
    image_transfers.count = count + 1;
    dst->rect.w = (sint16)(uint16)component;
    component = (uint16)rect->h;
    dst->rect.h = (sint16)(uint16)component;
    return 0;
}

uint32 image_transfer_enqueue_copy(const PSX_RECT *rect, sint32 x, sint32 y)
{
    uint32 count;
    IMAGE_TRANSFER_COMMAND *dst;
    uint16 component;
    FUNCTION_MARKER(0x800293BC, "SLUS_004.02");
    count = image_transfers.count;
    if ((sint32)count >= 32)
        return 1;
    dst = &image_transfers.commands[count];
    dst->kind = 2;
    component = rect->x;
    dst->rect.x = component;
    component = rect->y;
    dst->rect.y = component;
    component = rect->w;
    image_transfers.count = count + 1;
    dst->rect.w = component;
    component = rect->h;
    dst->x = (uint16)x;
    dst->y = (uint16)y;
    dst->rect.h = component;
    return 0;
}

uint32 image_transfer_enqueue_clear(const sint16 *rect)
{
    uint32 count;
    IMAGE_TRANSFER_COMMAND *packet;
    uint32 width;
    uint32 height;

    FUNCTION_MARKER(0x8002943C, "SLUS_004.02");
    count = image_transfers.count;
    if ((sint32)count >= 32)
        return 1;
    packet = &image_transfers.commands[count];
    packet->kind = 3;
    packet->rect.x = (sint16)(uint16)rect[0];
    packet->rect.y = (sint16)(uint16)rect[1];
    width = (uint16)rect[2];
    image_transfers.count = count + 1;
    packet->rect.w = (sint16)(uint16)width;
    height = (uint16)rect[3];
    packet->rect.h = (sint16)(uint16)height;
    return 0;
}
