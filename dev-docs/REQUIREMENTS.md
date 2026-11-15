# gyldan-base: requirements

Status: 16 November 2026. Requirements, with proposed interfaces. A signature
marked *proposed* is a starting point for review, not a decision.

## Purpose

gyldan-base is the vocabulary every other gyldan repository shares: numbers
that carry their meaning, the one UUID type, bytes and checksums, numbers with
a fixed byte order for file layouts, and the rule for what may be placed in
store memory.

It exists so that two repositories with nothing else in common, for example
[gyldan-catalog](../../gyldan-catalog/dev-docs/REQUIREMENTS.md) and
[gyldan-core](../../gyldan-core/dev-docs/REQUIREMENTS.md), use the same types
for the same things.

## Where it sits

- **Uses:** the C++ standard library only.
- **Used by:** gyldan-store, gyldan-generations, gyldan-files, gyldan-catalog,
  gyldan-journal, gyldan-mapped, gyldan-core, gyldan-engine, gyldan-shared and
  gyldan-testing. See [the repository map](../../dev-docs/repo-map.md).
- **Rules for the code:**
  [C++ coding standards](../../dev-docs/CPP_CODING_STANDARDS.md).

## Requirements

### General

- **BASE-1.** It depends on nothing but the C++ standard library. It makes no
  operating-system call and opens no file.
- **BASE-2.** It is header-only. A test includes only what it tests.
- **BASE-3.** It names no idea of the model (concept, instance, property,
  layer) and no idea of storage (segment, generation, journal).
- **BASE-4.** Nothing here is a second way to do something. gyldan has one
  UUID type, one set of fixed-order numbers and one checksum of each kind,
  and they are here.

### Typed numbers

- **BASE-10.** It supplies the machinery for a typed number: a number that is
  its own type, compares only with its own type, and converts to or from a
  built-in integer only where its author allows.
- **BASE-11.** A typed number has no public way to read its representation.
  The representation is reachable only by code that packs it into stored
  bytes or passes it to the operating system, through one named access type.
- **BASE-12.** Each typed number has only the operations that mean something
  for it. The machinery supplies comparison and nothing else; the number's
  author adds the rest.
- **BASE-13.** It defines the typed numbers that more than one repository
  needs and that belong to none of them: a count of bytes, a byte alignment,
  and a byte offset. Every other typed number is defined by the repository
  that owns its meaning.
- **BASE-14.** The representation of a typed number is a template parameter,
  so that a test can use a narrow one to reach wrap-around.

### UUIDs

- **BASE-20.** It defines the one UUID type: 16 bytes, with the text form
  8-4-4-4-12 in lowercase hexadecimal, a nil value, a total order and a hash.
- **BASE-21.** Parsing refuses anything that is not exactly the text form.
- **BASE-22.** It defines what a source of new UUIDs must provide, as a
  concept, so that every user of UUIDs takes the source as a parameter.
- **BASE-23.** It supplies a counting source that gives UUIDs in a fixed,
  repeatable order, for tests.
- **BASE-24.** A source for production takes each UUID from the operating
  system's entropy, and a process made by `fork` never repeats its parent's
  UUIDs. Because BASE-1 forbids operating-system calls here, that source is
  supplied by [gyldan-files](../../gyldan-files/dev-docs/REQUIREMENTS.md).

### Bytes and checksums

- **BASE-30.** It defines the type for a growable run of bytes and the type
  for a read-only view of bytes.
- **BASE-31.** It supplies CRC-32C and SHA-256 over a view of bytes, each
  usable in one call and incrementally.
- **BASE-32.** It supplies reading and writing of 8, 16, 32 and 64-bit numbers
  and of UUIDs at a position in a run of bytes, in the byte order of BASE-40. A read past the end of the view is refused, not undefined.

### Numbers with a fixed byte order

- **BASE-40.** It supplies fixed-width number types whose bytes are in one
  byte order on every machine: big-endian. They are used in the headers of
  files, in the journal, and for the words a structure keeps in store memory.
- **BASE-41.** Such a type is plain data of exactly its width, valid in mapped
  bytes as they are, with no constructor that runs and no padding.
- **BASE-42.** Only the fixed-width integer types are accepted. A
  platform-sized type such as `long` is refused at compile time.
- **BASE-43.** A conversion that could lose a value is refused at compile
  time, judged by type alone.

### Plain values

- **BASE-50.** It defines, as concepts, what may be placed in store memory:
  - a plain value: trivially copyable and standard layout;
  - a store object: standard layout and trivially destructible, holding no
    address of its own or of anything else.
- **BASE-51.** These concepts are the only place those rules are written.
  Every data structure and every store uses them.

### Errors

- **BASE-60.** Every error type in gyldan carries a named reason that a caller
  or a test can ask for. No caller has to read a message to learn what
  happened.
- **BASE-61.** It defines the one error that many repositories share: stored
  bytes that are not what this code wrote. Every other error is defined by
  the repository that raises it.
- **BASE-62.** Building an error's message costs nothing unless the error is
  raised.

## Interface (proposed)

Namespace `gyldan::base`.

```cpp
// ---- typed numbers
struct NumberAccess;                      // the one way to a representation

template<class Derived, std::unsigned_integral Representation>
class TypedNumber {
public:
    friend constexpr bool operator==(const Derived&, const Derived&) noexcept;
    friend constexpr std::strong_ordering operator<=>(const Derived&, const Derived&) noexcept;
protected:
    constexpr explicit TypedNumber(Representation value) noexcept;
    constexpr Representation raw() const noexcept;   // for Derived's own operations
};

struct NumberAccess {
    template<class Derived, class Representation>
    static constexpr Representation raw(const TypedNumber<Derived, Representation>&) noexcept;
    template<class Number, class Representation>
    static constexpr Number make(Representation value) noexcept;
};

class Alignment : public TypedNumber<Alignment, std::uint64_t> {
public:
    template<class T> static constexpr Alignment of() noexcept;
    static constexpr Alignment word() noexcept;                  // eight bytes
    static constexpr Alignment bytes(std::uint64_t power_of_two);  // throws otherwise
    friend constexpr Alignment stricter(Alignment, Alignment) noexcept;
};

class ByteCount : public TypedNumber<ByteCount, std::uint64_t> {
public:
    template<class T> static constexpr ByteCount of() noexcept;
    static constexpr ByteCount zero() noexcept;
    static constexpr ByteCount kibibytes(std::uint64_t count) noexcept;
    static constexpr ByteCount mebibytes(std::uint64_t count) noexcept;
    constexpr bool is_zero() const noexcept;
    constexpr bool is_multiple_of(ByteCount unit) const noexcept;
    friend constexpr ByteCount operator+(ByteCount, ByteCount) noexcept;
};

class ByteOffset : public TypedNumber<ByteOffset, std::uint64_t> {
public:
    static constexpr ByteOffset zero() noexcept;
    constexpr bool is_aligned(Alignment) const noexcept;
    constexpr ByteOffset aligned_up(Alignment) const noexcept;
    friend constexpr ByteOffset operator+(ByteOffset, ByteCount) noexcept;
    friend constexpr ByteCount distance(ByteOffset from, ByteOffset to);  // throws if to < from
};

// ---- UUIDs
class Uuid {
public:
    using Bytes = std::array<std::uint8_t, 16>;
    constexpr Uuid() noexcept;                                   // nil
    static constexpr Uuid from_bytes(const Bytes&) noexcept;
    static constexpr Uuid parse(std::string_view text);          // throws InvalidUuidText
    constexpr const Bytes& bytes() const noexcept;
    constexpr bool is_nil() const noexcept;
    std::string text() const;
    friend constexpr auto operator<=>(const Uuid&, const Uuid&) noexcept = default;
};
template<> struct std::hash<gyldan::base::Uuid>;

template<class Source>
concept UuidSource = requires(Source& source) {
    { source.next() } -> std::same_as<Uuid>;
};

class CountingUuidSource {       // repeatable, for tests
public:
    Uuid next();
};

// ---- bytes and checksums
using Bytes = std::vector<std::uint8_t>;
using ByteView = std::span<const std::uint8_t>;

class Crc32c {
public:
    static Checksum32 of(ByteView bytes) noexcept;
    void add(ByteView bytes) noexcept;
    Checksum32 value() const noexcept;
};

class Sha256 {
public:
    using Digest = std::array<std::uint8_t, 32>;
    static Digest of(ByteView bytes) noexcept;
    void add(ByteView bytes) noexcept;
    Digest finish() noexcept;
};

// ---- numbers with a fixed byte order, for file layouts
template<WireInteger T> class Fixed;      // sizeof(Fixed<T>) == sizeof(T)
using FixedU16 = Fixed<std::uint16_t>;
using FixedU32 = Fixed<std::uint32_t>;
using FixedU64 = Fixed<std::uint64_t>;
//   constexpr T value() const noexcept;
//   constexpr Fixed& operator=(T) noexcept;

// ---- what may be placed in store memory
template<class T>
concept PlainValue = std::is_trivially_copyable_v<T> && std::is_standard_layout_v<T>;
template<class T>
concept StoreObject = std::is_standard_layout_v<T> && std::is_trivially_destructible_v<T>;

// ---- the shared error
enum class Damage { /* named reasons */ };
class Damaged : public std::runtime_error {
public:
    Damage reason() const noexcept;
};
```

`Checksum32` is a typed number of this repository. The readers and writers of
BASE-32 are free functions over `Bytes` and `ByteView`; their names are not
proposed here.

## Tests required

- Each typed number: that it does not compare with, or convert from, another
  typed number or a built-in integer. These are compile-time checks.
- `Uuid`: text out and in for random values; every malformed text refused;
  order and hash agree with the bytes.
- Checksums: the published test vectors for CRC-32C and SHA-256; incremental
  use gives the same result as one call.
- Fixed-order numbers: the same bytes on a little-endian and a big-endian
  host; size and alignment as required.
- The two concepts: accepted and refused types, as compile-time checks.

## Out of scope

- Any typed number that one repository owns: segment numbers, generation
  numbers, object ids, change numbers.
- Integers of any size:
  [gyldan-bigint](../../gyldan-bigint/dev-docs/REQUIREMENTS.md).
- Byte forms whose order is the values' order:
  [gyldan-key-encoding](../../gyldan-key-encoding/dev-docs/REQUIREMENTS.md).
- The common header of a file:
  [gyldan-catalog](../../gyldan-catalog/dev-docs/REQUIREMENTS.md).

## Settled choices

Choices that need no further decision.

- **New UUIDs are random,** version 4.
- **One error is shared:** `Damaged` (BASE-61). There is no common base class
  for gyldan's errors.

## Open decisions

None.
