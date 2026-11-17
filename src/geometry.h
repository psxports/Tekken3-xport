#ifndef GEOMETRY_H
#define GEOMETRY_H

#include "xport.h"
#include "psx.h"

typedef union {
    uint32 words[2];
    SVECTOR vector;
} GEOMETRY_VERTEX;

typedef char GEOMETRY_VERTEX_LAYOUT[(sizeof(GEOMETRY_VERTEX) == 8) ? 1 : -1];

void geometry_project_vertices(const GEOMETRY_VERTEX *vertices, uint32 *scr, uint16 *depths, uint32 count);

uint32 *geometry_project_aux_vertices(const uint32 *src, uint32 *output, uint32 count);

uint32 geometry_dir_angle16(uint32 x, uint32 z);

uint32 geometry_dir_angle12(uint32 x, uint32 z);

uint32 geometry_integer_sqrt(uint32 val);
uint32 geometry_vector_angles12(uint32 x, uint32 y, uint32 z, uint16 *angles);

uint32 geometry_project_point_quarter_depth(const SVECTOR *src, uint32 *output);

uint32 geometry_gte_sq_root(uint32 val);
uint32 geometry_sdk_sq_root(uint32 val);

#endif
