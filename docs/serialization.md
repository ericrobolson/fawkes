# Saving and restoring

Include game_json.hpp. Generated codecs walk validated fields and enum tags,
including empty component records. The outer object carries game, version,
type and data. GameState data includes slots and, for ECS games, nextId and
an entities array. Each array element contains id and components keyed by name.
An empty tag is an empty object. IDs are unsigned integers. Consumers must
preserve 64-bit precision.

```cpp
auto text = selected::json_codec::encode(game.state());
auto decoded = selected::json_codec::decode<selected::GameState>(text);
if (!decoded) return false;
auto resumed = selected::Session::restore(std::move(decoded.value));
if (!resumed || resumed.value.snapshot() != game.snapshot()) return false;
```

Decoding checks schema, keys, ranges, increasing unique IDs, the allocation
cursor, named component layouts, references and invariants. State validation
does not prove reachability through legal commands. Standalone commands and
facts have no world context. Their ID representation is checked at decode,
and existence is checked at submission or replay. Use command replay to
verify legality. Event replay assumes trusted resolved facts.

Restoring state starts empty command and event journals. To retain historical
sequence numbers replay the original commands from the original initial
state. A suffix journal alone requires its starting snapshot for continuation.

Binary encoding is independent of JSON. The original RPS bytes are unchanged.
After the slots, ECS snapshots append U64 next ID and U64 live count, then
each U64 ID in increasing order. For every declared component write one
presence byte followed, when present, by the ordered field encodings.
Entity references take eight little-endian bytes. Internal handles and
pointers never enter either representation. The benchmark adds its external
seed to the bytes used for its final digest.
