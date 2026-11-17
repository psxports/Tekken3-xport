#ifndef RESOURCE_QUEUE_H
#define RESOURCE_QUEUE_H

#include "xport.h"
#include "actor_resource.h"

typedef struct RESOURCE_ARCHIVE_SECTION
{
    const uint8 *data;
    uint32 address;
    uint32 size;
} RESOURCE_ARCHIVE_SECTION;

void resource_queue_initialize_state(void);

uint32 resource_file_size(uint32 file);
void resource_archive_sections(uint32 address, uint32 size, const uint8 *native_data, RESOURCE_ARCHIVE_SECTION *sections, uint32 count);

void resource_queue_init(void);
void resource_queue_clear(void);
uint32 resource_queue_is_busy(void);
void resource_queue_add(sint32 file, uint32 dst, uint8 *native_dst, uint32 native_capacity);
void resource_queue_add_mapped(sint32 file, ACTOR_RESOURCE_INPUT dst);
void resource_queue_start(void);
sint32 resource_queue_pump(void);

uint32 resource_archive_member_address(ACTOR_RESOURCE_INPUT storage, RESOURCE_ARCHIVE_SECTION archive, sint32 idx);

#endif
