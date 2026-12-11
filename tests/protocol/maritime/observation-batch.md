# Observation batching

Configure `maxBatchItems` on both applications and dedicate the receiving UDP
port to batches. Use `maxPayloadBytes` for the smallest selected bearer’s
observation payload budget. The outer v1 header remains 23 bytes.

The batch consists of a version byte, an unsigned 16-bit count and the items.
Each item carries an unsigned 64-bit sample sequence, unsigned 64-bit sample
generation timestamp in nanoseconds, unsigned 16-bit reading length and the
18-byte numeric reading. All multibyte fields use network byte order. The
inner sequence must match the item sequence. The outer timestamp is the flush
time and has its own record sequence.

The source flushes on the count or byte limit, before appending an item that
would exceed the byte limit, or at the oldest item’s timer deadline. The
quoted `maxBatchWait` parameter takes an exact decimal duration such as
`"1ns"`. The duration must be representable both as simulation ticks and
as whole wire nanoseconds.

The receiver checks every item and both history limits before accepting a new
batch. A retained identical outer record counts as a duplicate batch with
zero item outcomes. Distinct outer records can contain an already accepted
item, which then counts as an item duplicate. The `batchItemReceived` signal
exposes each newly accepted item with its own sequence and timestamp.

The protocol fixture checks a 194-byte cap, count-based flush, a same-tick
age flush followed by cap suppression, and a one-nanosecond wait at picosecond
simulation resolution. The unit test covers the independent 39-byte vector
and example exact-fit, oversized, truncated and invalid inputs.

The two crash controls terminate one pending batch each. One crashes
halfway through its wait and the other at the flush tick. The admission
module test isolates capacity exhaustion in each history and exercises
a repeated outer batch whose inner item has already expired.
