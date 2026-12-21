#ifndef MODEL_RESOURCE_H
#define MODEL_RESOURCE_H

#include <stddef.h>

#include "actor_resource.h"

typedef struct ACTOR_AUX_RESOURCE_WIRE
{
    uint32 packet_banks[2];
    uint32 topology;
    uint32 triangle_count;
    uint32 quad_count;
    uint32 vertex_streams[18];
} ACTOR_AUX_RESOURCE_WIRE;

struct ACTOR_AUX_STORAGE;

typedef struct ACTOR_AUX_FIELD_VIEWS
{
    uint32 *packet_banks[2];
    uint32 *topology;
    uint32 *triangle_count;
    uint32 *quad_count;
    uint32 *vertex_streams[18];
} ACTOR_AUX_FIELD_VIEWS;

typedef struct ACTOR_AUX_RESOURCE
{
    ACTOR_AUX_RESOURCE_WIRE *wire;
    struct ACTOR_AUX_STORAGE *storage;
    ACTOR_AUX_FIELD_VIEWS fields;
} ACTOR_AUX_RESOURCE;

#define auxiliary_resource_field(record, field) (*((record)->fields.field))

typedef struct
{
    ACTOR_AUX_RESOURCE *resource;
    uint32 encoded_base;
} ACTOR_AUX_RESOURCE_SOURCE;

typedef char ACTOR_AUX_RESOURCE_LAYOUT[(sizeof(ACTOR_AUX_RESOURCE_WIRE) == 92 && offsetof(ACTOR_AUX_RESOURCE_WIRE, topology) == 8 && offsetof(ACTOR_AUX_RESOURCE_WIRE, vertex_streams) == 20) ? 1 : -1];

typedef union ACTOR_MODEL_STREAMS ACTOR_MODEL_STREAMS;

union ACTOR_MODEL_STREAMS
{
    uint32 word[5];

    struct
    {
        uint32 vertex_stream;
        uint32 animation_table;
        uint32 lighting_stream;
        uint32 polygon_stream;
        uint32 tex_packet_stream;
    };
};

typedef struct ACTOR_MODEL_RECORD_WIRE
{
    uint32 metadata[4];
    ACTOR_MODEL_STREAMS streams;
    uint32 bind_translation[3];
    sint32 parent;
    uint32 metadata_tail;
} ACTOR_MODEL_RECORD_WIRE;

struct ACTOR_MODEL_RESOURCE;

typedef struct ACTOR_MODEL_STREAM_VIEWS
{
    uint32 *word[5];
} ACTOR_MODEL_STREAM_VIEWS;

typedef struct ACTOR_MODEL_FIELD_VIEWS
{
    uint32 *metadata[4];
    ACTOR_MODEL_STREAM_VIEWS streams;
    uint32 *bind_translation[3];
    sint32 *parent;
    uint32 *metadata_tail;
} ACTOR_MODEL_FIELD_VIEWS;

typedef struct ACTOR_MODEL_RECORD
{
    ACTOR_MODEL_RECORD_WIRE *wire;
    struct ACTOR_MODEL_RESOURCE *resource;
    ACTOR_MODEL_FIELD_VIEWS fields;
} ACTOR_MODEL_RECORD;

#define model_resource_field(record, field) (*((record)->fields.field))
#define model_stream_field(view, stream) (*((view).word[stream]))

typedef char ACTOR_MODEL_LAYOUT[sizeof(ACTOR_MODEL_STREAMS) == 20 && sizeof(ACTOR_MODEL_RECORD_WIRE) == 56 && offsetof(ACTOR_MODEL_RECORD_WIRE, streams) == 16 && offsetof(ACTOR_MODEL_RECORD_WIRE, bind_translation) == 36 && offsetof(ACTOR_MODEL_RECORD_WIRE, parent) == 48 && offsetof(ACTOR_MODEL_RECORD_WIRE, metadata_tail) == 52 ? 1 : -1];

enum
{
    ACTOR_MODEL_RECORD_COUNT = 27
};

typedef struct
{
    ACTOR_MODEL_RECORD *recs;
    uint32 encoded_base;
} ACTOR_MODEL_RESOURCE_SOURCE;

typedef enum ACTOR_MODEL_STREAM
{
    ACTOR_MODEL_VERTICES,
    ACTOR_MODEL_FRAMES,
    ACTOR_MODEL_LIGHTING,
    ACTOR_MODEL_POLYGONS,
    ACTOR_MODEL_TEXTURE_PACKETS
} ACTOR_MODEL_STREAM;

typedef enum ACTOR_AUX_STREAM_KIND
{
    ACTOR_AUX_TOPOLOGY,
    ACTOR_AUX_VERTICES,
    ACTOR_AUX_PACKETS
} ACTOR_AUX_STREAM_KIND;

ACTOR_MODEL_STREAM_VIEWS model_resource_stream_view(const ACTOR_MODEL_RECORD *rec);
ACTOR_MODEL_RECORD *model_resource_recs(ACTOR_RESOURCE_INPUT input, uint32 bytes);
uint8 *model_resource_load_bytes(ACTOR_MODEL_RESOURCE_SOURCE src, uint32 bytes);
ACTOR_RESOURCE_INPUT model_resource_stream_input(const ACTOR_MODEL_RECORD *rec, ACTOR_MODEL_STREAM stream);
ACTOR_AUX_RESOURCE *auxiliary_resource_rec(ACTOR_RESOURCE_INPUT input, uint32 bytes);
void auxiliary_resource_copy_payload(ACTOR_AUX_RESOURCE_SOURCE output, const uint8 *src, uint32 bytes);

ACTOR_RESOURCE_INPUT auxiliary_resource_input(const ACTOR_AUX_RESOURCE *resource, ACTOR_AUX_STREAM_KIND kind, uint32 idx);

#endif
