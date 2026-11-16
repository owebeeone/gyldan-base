// The second of two translation units that include every public header.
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

#include <gtest/gtest.h>

#include "translation_units.h"

namespace gyldan::base::testing {
namespace {

TEST(HeaderOnly, ValuesCrossTranslationUnits) {
    EXPECT_EQ(uuid_from_unit_a(), Uuid::parse("00112233-4455-6677-8899-AABBCCDDEEFF"));
    EXPECT_EQ(offset_from_unit_a(), ByteOffset::at(8));
    EXPECT_EQ(checksum_from_unit_a(), Crc32c::of(view_of("123456789")));
}

}  // namespace
}  // namespace gyldan::base::testing
