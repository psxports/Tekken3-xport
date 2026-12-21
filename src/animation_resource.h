#ifndef ANIMATION_RESOURCE_H
#define ANIMATION_RESOURCE_H

#include <stddef.h>

#include "actor_resource.h"

typedef struct ACTOR_ANIMATION_RECORD_WIRE
{
    uint32 pose;
    uint32 action_flags;
    uint32 action_attributes;
    uint32 commands;
    uint16 action_id;
    uint16 turn_delta;
    sint16 command_delay;
    uint16 airborne_step;
    uint8 pose_frames;
    uint8 secondary_kind;
    uint8 airborne_last_frame;
    uint8 reaction_frames;
    uint32 halfword_events;
    uint32 frame_events;
    uint32 flags;
    uint32 special_script;
    uint8 metadata_type;
    uint8 attack_first_frame;
    uint8 attack_last_frame;
    uint8 metadata_flags;
    uint16 contact_shape_flags;
    uint16 partner_motion_key;
    uint16 contact_limit_idx;
    uint16 contact_limit_aux;
} ACTOR_ANIMATION_RECORD_WIRE;

typedef char ACTOR_ANIMATION_RECORD_LAYOUT[sizeof(ACTOR_ANIMATION_RECORD_WIRE) == 56 && offsetof(ACTOR_ANIMATION_RECORD_WIRE, action_flags) == 4 && offsetof(ACTOR_ANIMATION_RECORD_WIRE, action_attributes) == 8 && offsetof(ACTOR_ANIMATION_RECORD_WIRE, commands) == 12 && offsetof(ACTOR_ANIMATION_RECORD_WIRE, action_id) == 16 && offsetof(ACTOR_ANIMATION_RECORD_WIRE, turn_delta) == 18 && offsetof(ACTOR_ANIMATION_RECORD_WIRE, command_delay) == 20 && offsetof(ACTOR_ANIMATION_RECORD_WIRE, airborne_step) == 22 && offsetof(ACTOR_ANIMATION_RECORD_WIRE, pose_frames) == 24 && offsetof(ACTOR_ANIMATION_RECORD_WIRE, secondary_kind) == 25 && offsetof(ACTOR_ANIMATION_RECORD_WIRE, airborne_last_frame) == 26 && offsetof(ACTOR_ANIMATION_RECORD_WIRE, reaction_frames) == 27 && offsetof(ACTOR_ANIMATION_RECORD_WIRE, halfword_events) == 28 && offsetof(ACTOR_ANIMATION_RECORD_WIRE, frame_events) == 32 && offsetof(ACTOR_ANIMATION_RECORD_WIRE, flags) == 36 &&
                                                   offsetof(ACTOR_ANIMATION_RECORD_WIRE, special_script) == 40 && offsetof(ACTOR_ANIMATION_RECORD_WIRE, attack_first_frame) == 45 && offsetof(ACTOR_ANIMATION_RECORD_WIRE, attack_last_frame) == 46 && offsetof(ACTOR_ANIMATION_RECORD_WIRE, contact_shape_flags) == 48 && offsetof(ACTOR_ANIMATION_RECORD_WIRE, partner_motion_key) == 50 && offsetof(ACTOR_ANIMATION_RECORD_WIRE, contact_limit_idx) == 52
                                               ? 1
                                               : -1];

typedef struct ACTOR_ANIMATION_FIELD_VIEWS
{
    uint32 *pose;
    uint32 *action_flags;
    uint32 *action_attributes;
    uint32 *commands;
    uint16 *action_id;
    uint16 *turn_delta;
    sint16 *command_delay;
    uint16 *airborne_step;
    uint8 *pose_frames;
    uint8 *secondary_kind;
    uint8 *airborne_last_frame;
    uint8 *reaction_frames;
    uint32 *halfword_events;
    uint32 *frame_events;
    uint32 *flags;
    uint32 *special_script;
    uint8 *metadata_type;
    uint8 *attack_first_frame;
    uint8 *attack_last_frame;
    uint8 *metadata_flags;
    uint16 *contact_shape_flags;
    uint16 *partner_motion_key;
    uint16 *contact_limit_idx;
    uint16 *contact_limit_aux;
} ACTOR_ANIMATION_FIELD_VIEWS;

typedef struct ACTOR_ANIMATION_RECORD
{
    ACTOR_ANIMATION_RECORD_WIRE *wire;
    ACTOR_ANIMATION_FIELD_VIEWS fields;
} ACTOR_ANIMATION_RECORD;

#define animation_record_field(record, field) (*((record)->fields.field))

ACTOR_ANIMATION_RECORD *animation_resource_rec(ACTOR_RESOURCE_INPUT input);

typedef struct ACTOR_ANIMATION_REFERENCE_VALUE
{
    uint32 encoded;
    ACTOR_ANIMATION_RECORD *rec;
} ACTOR_ANIMATION_REFERENCE_VALUE;

typedef struct ACTOR_ANIMATION_REFERENCE
{
    ACTOR_ANIMATION_REFERENCE_VALUE val;
} ACTOR_ANIMATION_REFERENCE;

enum ACTOR_MOTION_RESOURCE_SECTION
{
    MOTION_RESOURCE_COMMANDS = 0,
    MOTION_RESOURCE_RECORDS = 1,
    MOTION_RESOURCE_ANIMATIONS = 2,
    MOTION_RESOURCE_RECORD_HALFWORDS = 3,
    MOTION_RESOURCE_RECORD_WORDS = 4,
    MOTION_RESOURCE_MISSING_MASK = 5,
    MOTION_RESOURCE_POSE_DATA = 6,
    MOTION_RESOURCE_CAMERA_CHOICES = 7,
    MOTION_RESOURCE_CAMERA_TRACKS = 8,
    MOTION_RESOURCE_SCRIPT_DATA = 9,
    MOTION_RESOURCE_AUXILIARY_DATA = 10,
    MOTION_RESOURCE_TEXTURE_MOTION_FIRST = 11,
    MOTION_RESOURCE_TEXTURE_MOTION_SECOND = 12,
    MOTION_RESOURCE_SECTION_COUNT = 13
};

typedef struct ACTOR_MOTION_RESOURCE_HEADER_WIRE
{
    uint8 relocated;
    uint8 reserved;
    sint16 rec_count;
    uint32 sections[MOTION_RESOURCE_SECTION_COUNT];
} ACTOR_MOTION_RESOURCE_HEADER_WIRE;

typedef char ACTOR_MOTION_RESOURCE_HEADER_LAYOUT[(sizeof(ACTOR_MOTION_RESOURCE_HEADER_WIRE) == 56 && offsetof(ACTOR_MOTION_RESOURCE_HEADER_WIRE, rec_count) == 2 && offsetof(ACTOR_MOTION_RESOURCE_HEADER_WIRE, sections) == 4) ? 1 : -1];

typedef struct ACTOR_MOTION_RESOURCE_HEADER
{
    ACTOR_MOTION_RESOURCE_HEADER_WIRE *wire;
} ACTOR_MOTION_RESOURCE_HEADER;

ACTOR_MOTION_RESOURCE_HEADER *motion_resource_header(ACTOR_MOTION_RESOURCE_HEADER_WIRE *wire);

typedef struct ACTOR_MOTION_RESOURCE_SOURCE
{
    uint32 encoded_base;
    struct ACTOR_MOTION_RESOURCE_HEADER *header;
} ACTOR_MOTION_RESOURCE_SOURCE;

ACTOR_RESOURCE_INPUT motion_resource_section_input(ACTOR_MOTION_RESOURCE_SOURCE src, enum ACTOR_MOTION_RESOURCE_SECTION section);

typedef struct ACTOR_MOTION_SECTION_VIEW
{
    ACTOR_RESOURCE_INPUT input;
} ACTOR_MOTION_SECTION_VIEW;

ACTOR_MOTION_SECTION_VIEW motion_animation_section_view(ACTOR_RESOURCE_INPUT input, uint32 required_bytes);
uint32 motion_animation_table_entry(ACTOR_MOTION_SECTION_VIEW view, uint32 idx);
void motion_animation_table_store(ACTOR_MOTION_SECTION_VIEW view, uint32 idx, uint32 val);
uint16 motion_animation_missing_mask(ACTOR_MOTION_SECTION_VIEW view, uint32 idx);

enum ACTOR_MOTION_RELOCATION_FIELD
{
    MOTION_RELOC_POSE,
    MOTION_RELOC_COMMANDS,
    MOTION_RELOC_POSE_FRAMES,
    MOTION_RELOC_SPECIAL_SCRIPT,
    MOTION_RELOC_FRAME_EVENTS,
    MOTION_RELOC_HALFWORD_EVENTS,
    MOTION_RELOC_COMMAND_DELAY
};

uint32 motion_animation_relocation_field(ACTOR_MOTION_SECTION_VIEW view, enum ACTOR_MOTION_RELOCATION_FIELD field);
void motion_animation_relocation_store(ACTOR_MOTION_SECTION_VIEW view, enum ACTOR_MOTION_RELOCATION_FIELD field, uint32 val);
uint8 motion_animation_pose_frame(ACTOR_RESOURCE_INPUT input, uint32 pointer);

enum
{
    ACTOR_ANIMATION_KSEG0_ALIAS = 0x80000000u >> 21
};

ACTOR_RESOURCE_INPUT animation_resource_payload_input(const ACTOR_ANIMATION_REFERENCE *src, uint32 payload_address);

const ACTOR_ANIMATION_RECORD_WIRE *animation_resource_rec_view(ACTOR_RESOURCE_INPUT input);

#endif
