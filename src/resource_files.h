#ifndef RESOURCE_FILES_H
#define RESOURCE_FILES_H

#include "xport.h"

/* report bytes copied even if the BNS read or close fails */
sint32 resource_read_archive(uint32 sector, uint32 offset, void *dst, uint32 bytes, uint32 *transferred);
sint32 resource_files_init(void);
sint32 resource_select_series(uint32 kind);

#endif
