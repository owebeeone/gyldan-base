// One of two translation units that include every public header, to show
// they link into more than one with no library to link (BASE-2).
#include "gyldan/base/byte_codec.h"
#include "gyldan/base/byte_quantity.h"
#include "gyldan/base/bytes.h"
#include "gyldan/base/crc32c.h"
#include "gyldan/base/error.h"
#include "gyldan/base/fixed.h"
#include "gyldan/base/number.h"
#include "gyldan/base/plain_value.h"
#include "gyldan/base/sha256.h"
#include "gyldan/base/store_object.h"
#include "gyldan/base/uuid.h"
#include "gyldan/base/uuid_source.h"
#include "gyldan/base/wire.h"

#include "translation_units.h"

namespace gyldan::base::testing {

Uuid uuid_from_unit_a() {
    return Uuid::parse("00112233-4455-6677-8899-aabbccddeeff");
}

ByteOffset offset_from_unit_a() {
    return ByteOffset::at(5).aligned_up(Alignment::word());
}

Checksum32 checksum_from_unit_a() {
    return Crc32c::of(view_of("123456789"));
}

}  // namespace gyldan::base::testing
