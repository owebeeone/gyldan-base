// Values made in another translation unit.
#pragma once

#include "gyldan/base/byte_quantity.h"
#include "gyldan/base/crc32c.h"
#include "gyldan/base/uuid.h"

namespace gyldan::base::testing {

Uuid uuid_from_unit_a();
ByteOffset offset_from_unit_a();
Checksum32 checksum_from_unit_a();

}  // namespace gyldan::base::testing
