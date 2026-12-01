---
status: accepted
---

# Interchangeable binary, JSON and CBOR save documents

The user chose JSON after considering RON and TOML, and requested owned data
structures that work with the current binary files before adding interchangeable
formats. JSON is an opt-in representation; binary 2.85 remains the default and
retains its exact record layouts, field widths, UTF-8 limits and compatibility
boundary from ADR 0002. This extends the available representations without
changing the existing binary contract or game rules.

A save document owns the already-disclosed data for its role: host state, a
player turn, orders, history, a race design, or a universe. It contains ordered
segments and records. An omitted private field remains absent; serialization
must not recover it from live game state. Capturing data can perform gameplay
preparation once; encoding an owned document cannot repeat those effects.

Binary, JSON and CBOR adapters share record schemas. JSON schema 1 uses readable field
names and arrays, while retaining enough binary metadata for byte-exact
conversion. Battle and AI chunks are grouped into logical payloads with their
original framing retained. Unknown/noncanonical binary records can be retained
by the binary adapter; JSON rejects them until they have a semantic model.
Unknown versions and fields are rejected rather than silently discarded.
Schema 2 moves derivable counts, lengths, masks and compression choices out of
editable data into optional encoding hints; schema 1 remains readable. CBOR uses
the same schema 2 tree with RFC 8949 self-description tag 55799, so it introduces
no independent game model.

Output is explicitly selected, while input is detected from content. Existing
file-family names remain stable. Production loaders apply JSON/CBOR documents
through an owned record cursor. Only the current record payload crosses the
existing gameplay application boundary; no temporary binary file, framing or XOR
stream is needed. The cursor preserves seeks, replay, marking, appended turns and
universe coordinates. Structured output accumulates owned records and validates
the document before publication. Desktop binary-envelope inspection retains an
isolated binary-image adapter. The format-selecting API stages and durably
publishes one file. Runtime saves now wrap related members and their backups
in recoverable family transactions with an OS lock and durable undo journal.
Cooperating readers recover interrupted saves before loading. Flat filenames
remain available to independent tools, which must honor the lock to avoid seeing
intermediate writes. `FGenerateTurn` also checkpoints session values, RNG state
and game heaps. Original allocations survive until commit; failure restores their
bytes and addresses without allocation, so callers can retry without reloading.
This checkpoint is for turn generation, not a general undo mechanism for editing.
The desktop persists its format preference; CLI options override it per invocation.

The implementation and public entry points are documented in
[Save pipeline](../SAVE-PIPELINE.md). Acceptance evidence includes exact corpus
round trips, malformed-input and failed-publication tests, runtime switching,
and native/host gameplay comparisons against the unchanged regression baseline.
