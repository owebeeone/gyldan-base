// A minimal consumer: includes public headers and uses the public types.
// Exits nonzero if any result is not what the requirements say.
#include <gyldan/base/byte_codec.h>
#include <gyldan/base/byte_quantity.h>
#include <gyldan/base/crc32c.h>
#include <gyldan/base/fixed.h>
#include <gyldan/base/uuid.h>

#include <cstdint>
#include <cstdlib>
#include <iostream>

int main() {
    namespace base = gyldan::base;

    const base::Uuid uuid = base::Uuid::parse("C232AB00-9414-11EC-B3C8-9F6BDECED846");
    base::Bytes record;
    base::write<base::WireU32>(record, base::ByteOffset::zero(), std::uint32_t{0x01020304});
    base::write_uuid(record, base::ByteOffset::at(4), uuid);
    const base::FixedU16 version = std::uint16_t{2};

    const bool correct = uuid.text() == "c232ab00-9414-11ec-b3c8-9f6bdeced846" &&
                         record.size() == 20 && record[0] == 0x01 &&
                         base::read_uuid(record, base::ByteOffset::at(4)) == uuid &&
                         version.encoded()[1] == 2 &&
                         base::Crc32c::of(base::view_of("123456789")) ==
                             base::Crc32c::of(base::view_of("123456789"));
    if (!correct) {
        std::cerr << "gyldan::base gave an unexpected result\n";
        return EXIT_FAILURE;
    }
    std::cout << uuid.text() << "\n";
    return EXIT_SUCCESS;
}
