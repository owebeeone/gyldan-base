# gyldan-base design

Status: 16 November 2026. Design for the first implementation. This document
implements the semantics of [REQUIREMENTS.md](REQUIREMENTS.md); API names beyond
that document's requirements remain proposed. No source has been implemented
or runtime test result claimed by this design pass.

## Responsibility and implementation boundary

This repository supplies the shared C++ vocabulary: semantic-number machinery,
byte quantities, UUID values and source concepts, byte views and codecs,
CRC-32C, SHA-256, fixed-order integer fields, storage admissibility concepts and
the shared `Damaged` exception. It has no production dependency beyond the C++
standard library. It knows neither database model nor storage organization.

An implementation agent may add headers, isolated tests and their build
description in this member. It may not implement OS entropy, file operations,
database IDs, transaction numbers or record formats here. OS entropy belongs to
[gyldan-files](../../gyldan-files/dev-docs/REQUIREMENTS.md); semantic numbers
belong to their meaning's owner. The current task authorizes documentation
only. External libraries and the other members are reference-only inputs.

Test dependencies are GoogleTest and the generic support of
[gyldan-testing](../../gyldan-testing/dev-docs/REQUIREMENTS.md). That support's
production dependency on base does not make base depend on it in production.
Bootstrap compilation of base headers must work with the standard library
alone, before the shared testing harness exists.

Follow the [shared brief](../../dev-docs/DESIGN_BRIEF.md),
[contract ownership](../../dev-docs/DEPENDENCY_CONTRACTS.md) and the stated
[C++ coding standards](../../dev-docs/CPP_CODING_STANDARDS.md). In particular,
there are no preprocessor conditionals, control-flow bodies are braced, and
semantic interfaces use named quantities. Proposed standards do not silently
become additional requirements; choices adopted below are identified as such.

## Header structure

The following layout is proposed. Each public header includes only its own
prerequisites and is independently includable in more than one translation
unit without a compiled base library.

| Header family | Owns | Does not own |
| --- | --- | --- |
| `number.h`, `byte_quantity.h` | `TypedNumber`, `NumberAccess`, byte count/offset/alignment | Domain-specific counters or arithmetic meaningful only to a caller |
| `uuid.h`, `uuid_source.h` | Canonical UUID bytes/text/order/hash, source concept, deterministic test source | OS entropy, global uniqueness registry |
| `bytes.h`, `byte_codec.h` | Owning bytes, borrowed views, bounded field reading/writing | File, frame or model formats |
| `fixed.h` | Exact-width big-endian fields and safe conversions | Atomic publication or pointer packing |
| `crc32c.h`, `sha256.h` | Portable incremental checksums | OS acceleration, cryptographic authentication policy |
| `plain_value.h`, `store_object.h` | One definition of admissible value/object rules and stored-field declarations | Allocation, relocation or transaction state |
| `error.h` | `Damaged`, common damage reasons, base-local errors | Common superclass for all Gyldan errors |

Implementations are inline or templates. Private helpers stay in their owning
header or a corresponding private header. There is no omnibus header required
by consumers and no `.cpp` library to link.

## Semantic numbers and arithmetic

`TypedNumber<Derived, Representation>` stores one unsigned representation and
supplies equality and ordering only between the exact derived type. It has no
conversion operator, public raw getter or inherited increment/addition. The
derived type owns its legal factories and operations. The representation is
a template parameter; byte quantities have narrow test forms and production
aliases using a documented 64-bit unsigned representation.

`NumberAccess` is the sole named representation bridge. Its operations belong
at codecs and OS adapters, never in ordinary model or container logic. They
must not allow `make<Alignment>` to bypass validation. Each number author
defines its permitted checked construction and packing access; an unsupported
conversion is ill-formed. The source check flags use of this bridge outside
designated representation-boundary files. This is an access convention plus
mechanical audit, not a claim that a public C++ symbol is inaccessible.

The requirements' raw-integer factory examples are proposed signatures.
Normal APIs take `ByteCount`, `ByteOffset` and `Alignment`; literal/input
conversion occurs through the named bridge or a checked semantic factory at
the representation boundary. Do not add an untyped `.value()` for convenience.

The following arithmetic behavior is a local design choice to prevent silent
wrap-around. Operations either return their exact result or raise a base-local
`InvalidQuantity` with a named reason; the proposed `noexcept` arithmetic in
the requirements is therefore not copied unchanged.

| Type | Permitted operations | Invalid case |
| --- | --- | --- |
| Byte count | Zero, object size, unit scaling, sum, nonzero-unit divisibility | Overflow; divisibility by a zero unit |
| Byte offset | Zero, offset plus count, distance to a later offset, alignment query, align upward | Overflow; negative distance |
| Alignment | Object alignment, word alignment, validated power-of-two size, stricter of two | Zero or a non-power-of-two value |

Check subtraction or division bounds before addition/multiplication; alignment
rounding must not wrap near the representation maximum. Named reasons are
`overflow`, `invalid_alignment`, `reversed_distance` and `zero_unit` (proposed
spelling). A failed operation changes no operand. Narrow representations make
every boundary case reachable in a small test.

## UUID values and sources

`Uuid` contains exactly 16 canonical bytes. Nil is all zero. Equality compares
those bytes; order is their unsigned lexicographic order. Text formatting uses
36 characters, lowercase hexadecimal and separators after groups of 8, 4, 4,
4 and 12 digits. The parser accepts exactly this project form: no uppercase,
braces, whitespace, URN prefix, omitted separator or trailing characters.
Parsing and formatting preserve all 128 bits, including nil and reserved UUID
versions; generating version 4 UUIDs is a separate source obligation.

The parser validates length and every character before returning a value. It
raises `InvalidUuidText` with `wrong_length`, `wrong_separator` or
`invalid_digit`, including a bounded character position if useful. It never
returns a partial UUID. The hash uses all bytes and equal UUIDs have equal
hashes; its algorithm is not a persistent format, and hash iteration order
must never control deterministic storage layout.

`UuidSource` requires a stateful `next()` returning this same `Uuid` type.
Callers receive a source through their traits or constructor. Base creates no
global generator and never calls `random_device`, OS APIs or an entropy file.
Production `SystemUuidSource` is supplied by files, with fresh OS entropy for
each generated version 4 UUID and fork-safe behavior (BASE-24 / FILES-51).
The variant/version bit layout follows [RFC 9562 section 5.4](https://www.rfc-editor.org/rfc/rfc9562#section-5.4).

`CountingUuidSource` is explicitly a deterministic test double, not a random
source. Its proposed sequence is increasing nonzero 128-bit values in canonical
byte order, starting at one; separately constructed default sources repeat the
same sequence. It refuses exhaustion rather than wrapping to nil or repeating.
It is intentionally not a security or concurrent identity service. A test
needing independent namespaces supplies independently configured sources.

UUID values can be copied freely and shared read-only. Sources are owned by
their caller and need external synchronization if shared by writing threads.
No database or process lifetime is retained by a UUID value.

## Bytes, bounded codecs and fixed-order fields

`Bytes` owns a contiguous growable sequence of octets; `ByteView` is a borrowed
read-only span. The view retains no owner. It expires when its owner is
destroyed, resized in a way that invalidates addresses, or otherwise invalidates
the viewed bytes. Codecs never retain a supplied view beyond the call.

Field helpers take a view or owning byte sequence, a `ByteOffset` and a
declared width/type. They read and write unsigned and signed 8-, 16-, 32- and
64-bit quantities and UUIDs. The whole range is validated before accessing or
modifying it, using `at <= length` and `width <= length - at` to avoid overflow.
Short input raises `Damaged` with `truncated`; a caller's insufficient output
range raises a base-local `ByteRangeError`. An in-place write does not extend
the buffer implicitly and leaves it untouched on validation failure. A
separate append helper may grow `Bytes`, subject to normal allocation failure.

All numeric wire fields use big-endian byte order. Byte operations assemble
or split the unsigned representation explicitly, so unaligned views are safe
and host endianness does not change the bytes. Signed fields use a specified
two's-complement bit encoding and range-aware conversion; avoid signed shifts
or overflow while constructing the bits. UUID codecs copy canonical bytes,
without platform GUID field rearrangement.

### Fixed-width type resolution

BASE-42 requires rejecting platform-sized integer spelling, but its proposed
`Fixed<std::uint64_t>` cannot portably distinguish that alias from its
underlying built-in type. An alias does not create a new C++ type; this is a
language constraint, not a missing trait. See the
[C++ typedef rule](https://www.eel.is/c%2B%2Bdraft/dcl.typedef).

The proposed resolution is nominal width tags (`WireU8`, `WireU16`, `WireU32`,
`WireU64` and signed equivalents), with `Fixed<WireU64>` and the public alias
`FixedU64`. `Fixed<long>` and all raw-integral template arguments are rejected,
even where a fixed-width typedef aliases that integer. Consumer code normally
uses the named `FixedU16`, `FixedU32` and `FixedU64` aliases. This changes only
an explicitly proposed signature while preserving the requirement's portable
width intent. The coordinator must keep consumer designs consistent with it.

Each fixed field holds only its exact-width byte array, has alignment one,
no padding, no default member initializer and no constructor that writes.
All byte patterns are valid representations. Its storage adapter packs and
unpacks semantic values through `NumberAccess`; raw integer work stays within
that adapter. A conversion is available only if the destination type's entire
range contains the source type's range, including signedness. A particular
small runtime value does not make an otherwise narrowing conversion legal.

`Fixed` is not an atomic type. Consumers needing lock-free word publication
must provide that mechanism in their own owner; silently adding byte-by-byte
atomicity claims to these fields would be incorrect. Likewise, base defines
layout and encoding, not the lifetime-start mechanism for objects in mapped
storage. Byte codecs can always read/write raw views without pretending the
view already contains a live C++ object.

## Checksums

CRC-32C and SHA-256 are header-only portable software implementations. They
have fixed-size state, allocate nothing, consume exactly the supplied octets
and are independent of chunk boundaries. Neither includes framing, padding
belonging to a file format, or an omitted checksum field on the caller's behalf.

CRC-32C uses the Castagnoli polynomial, reflected update convention, initial
all-one state and final complement. A compile-time table is a local performance
choice. `value()` does not reset or mutate the running state. `Checksum32` is
a semantic type; writing it as a field uses the normal big-endian codec.
Protocol-specific checksum byte ordering from a reference must not override
Gyldan's field order. Test against the vectors in
[RFC 3720 appendix B.4](https://www.rfc-editor.org/rfc/rfc3720#appendix-B.4).

SHA-256 follows [FIPS 180-4](https://csrc.nist.gov/pubs/fips/180-4/upd1/final):
fixed block processing, a partial-block buffer and tracked message length,
producing 32 digest bytes in standard digest order. The proposed `finish()`
finalizes a copy, making repeated finish calls identical and allowing the
original state to accept later input. It detects message-length overflow
before changing state; this requires a named local failure and revises the
proposed unconditional `noexcept` on `add()`. No OS or external crypto library
is a prerequisite. Acceleration is optional future work, not first-build scope.

Checksum state is caller-owned and not concurrently mutable. One-call methods
are wrappers around the same incremental implementation; they must not become
independent algorithms that can drift.

## Admissible stored objects

`PlainValue` remains exactly the required combination of trivially copyable
and standard layout. It is not sufficient proof of persistence safety: a raw
pointer can satisfy both traits. `StoreObject` additionally requires standard
layout, trivial destruction and the absence of process addresses, including
addresses hidden in nested records or containers.

The proposed concept in the requirements checks only the first two facts and
cannot establish the third. The design therefore adds a proposed explicit
stored-field schema for user-defined records. Its field descriptors recursively
accept approved address-free leaf types and approved stored-reference wrappers;
they reject raw pointers, C++ references, owning STL containers and unregistered
nested records. A noncopyable stored-reference field is permitted: trivial
destruction does not require a copy constructor. `StoreObject` combines the
ordinary traits with this schema's admissibility result.

A companion syntax-aware check verifies that the schema lists every nonstatic
field and inspects all registered records, including inactive platform source
files. The type concept alone must not be advertised as reflecting arbitrary
members. The schema and structural policy live here, with common checker
plumbing coordinated through testing. A missed field is a build/source-check
failure, not a default opt-in. A simple pointer-free struct, a noncopyable
stored-reference record, an omitted-field schema and nested pointers are all
required fixtures.

This machinery detects structural address-bearing types; it cannot prove that
an arbitrary integer was never manufactured from an address. Prohibiting that
encoding is an author obligation checked at the named representation boundary.
Schema registration is evidence of an audited storage contract, not permission
to cast addresses to integers. A structure whose `PlainValue` template argument
is address-bearing must fail when its stored node is checked as a `StoreObject`.

Stores own zero-filling, alignment, initialization, object lifetime and the
rules for making a copy. They must not infer from `StoreObject` that a type is
trivially copyable or that `memcpy` automatically starts its lifetime. Those
are separate checks where the store chooses its cloning mechanism.

## Errors and success-path cost

`Damaged` is the only cross-repository error type supplied here; it derives
from `std::runtime_error`, not a new common Gyldan superclass. Its `reason()`
returns a named `Damage` value. Proposed generic categories are `truncated`,
`invalid_encoding`, `checksum_mismatch`, `out_of_range` and
`inconsistent_fields`. Domain owners may add structured context but must not
force callers to parse prose or duplicate a shared `Damaged` class.

Other repositories own their operational errors, including locks, I/O,
transaction outcomes and model validation. Ordinary absence is a result where
the caller's contract says so, not generic damage. Base's own parse, range,
quantity and checksum-length failures have their own named local reasons.

Successful checks perform comparisons only. In particular, no preformatted
message, string conversion, diagnostic stream or exception object is created
before the failing branch is selected. On failure, the exception owns its
message and any copied context, so it never borrows a short-lived `ByteView`.
No exact timing promise is made; successful numeric/UUID comparison, codec
reads and incremental checksum updates allocate no heap memory. Formatting
UUID text and growing an owning byte sequence may allocate as their API says.

The [shared design rationale](../../dev-docs/DESIGN_RATIONALE.md) explains the
cross-component identity, diagnostic-cost and dependency policies. This
document defines their complete base contracts and acceptance checks.

## Requirement coverage and acceptance

Base owns the unit tests in this table. Consumers additionally test the
semantic types in their own layouts and error boundaries; they import rather
than reimplement the base rules.

| Requirements | Design coverage | Acceptance check |
| --- | --- | --- |
| BASE-1, BASE-2, BASE-3, BASE-4 | Responsibility, header structure | Compile every public header alone and in multiple translation units; audit includes/symbols for forbidden dependencies and duplicate primitives. |
| BASE-10, BASE-11, BASE-12 | Semantic numbers | Negative compile checks for mixed comparison/conversion, raw getter and nonsensical inherited arithmetic; audit NumberAccess callers. |
| BASE-13, BASE-14 | Byte quantities and narrow variants | Sizes/alignments/offsets remain distinct; enumerate narrow overflow, wrap, zero-unit and align-up edges. |
| BASE-20, BASE-21 | UUID value and strict parser | Round-trip arbitrary byte patterns; exact malformed-form cases; byte order, hash equality, nil, size and copying checks. |
| BASE-22, BASE-23, BASE-24 | Source concept and ownership split | Positive/negative source concept checks; repeatable counting and exhaustion; files owns actual entropy/fork integration tests. |
| BASE-30, BASE-32 | Borrowed bytes and bounded codecs | All widths and UUID at aligned/unaligned offsets; short range, overflow-sized offsets, unchanged output on failure and view lifetime tests. |
| BASE-31 | Checksums | Published CRC/SHA vectors; empty input; every split of small inputs; block boundary and repeated-finalization tests; no allocations during updates. |
| BASE-40, BASE-41 | Fixed byte layouts | Golden big-endian octets under explicit host-independent codec tests; exact size/alignment, no padding/writing constructor; real target compilation on supported systems. |
| BASE-42, BASE-43 | Nominal wire tags and type-level range gate | Reject raw-integral/platform-sized template inputs and all potentially narrowing conversions; accept lossless signed/unsigned combinations only. |
| BASE-50, BASE-51 | Concepts, schemas and field audit | Trait positive/negative fixtures; noncopyable valid record; hidden pointer, omitted field, nontrivial destructor and nested invalid record rejection. |
| BASE-60, BASE-61, BASE-62 | Error policy and cold formatting | Assert named reasons without matching strings; no shared Gyldan base class; instrument successful paths for zero diagnostic construction. |

Testing source checks inspect syntax rather than regular-expression brace
counts: every `if`, `else`, loop and `do` body is compound; attributes remain
with their declaration; every platform source is included in the inventory.
Base itself needs no conditional platform section. Actual tests on all three
supported targets remain implementation work; a syntax audit is not a claim
that Linux or Windows binaries have already run.

## Implementation sequence and completion

1. Define semantic-number machinery, checked byte quantities and local error
   reasons. Make the negative compile fixtures pass before consumers adopt it.
2. Implement UUID value/text/order/hash and the deterministic source; publish
   the source handshake to files without adding an OS dependency here.
3. Implement bytes, nominal wire widths and codecs; freeze golden byte vectors
   with catalog, journal and generations before their formats are implemented.
4. Implement checksums and validate against independent standard vectors,
   including incremental boundary cases.
5. Define storage schemas and their completeness audit with store, generations
   and testing; verify pointer-free and noncopyable examples before accepting
   consumer node types.
6. Run isolated and aggregate header checks, GoogleTest suites and syntax checks
   on the supported build matrix. Check consumers use the same shared types.

Completion means every BASE requirement has an acceptance result, all consumers
can include the selected primitives without a compiled base library, no OS or
storage/model dependency has appeared, and no success-path diagnostic allocation
remains. No base feature is marked deferred by the requirements.

The precise width-tag/schema/error names and arithmetic exception spelling need
provider-consumer compilation handshakes, but their required semantics are
defined here. These are bounded API questions; they do not authorize a new
dependency or postponement of the address-safety, width or overflow checks.
