# SPDX-License-Identifier: LGPL-3.0-or-later

"""Bounded fault and wire controls for a debited Spray-and-Wait offer."""

import struct
from dataclasses import dataclass, replace


@dataclass(frozen=True)
class Offer:
    sender: int
    recipient: int
    sequence: int
    bundle: str
    credits: int
    expires: int


class ReceivingLedger:
    """Reference state retained outside the volatile receiver session."""

    def __init__(self, maximum_entries, store_capacity):
        self.maximum_entries = maximum_entries
        self.store_capacity = store_capacity
        self.accepted = {}
        self.stored = {}

    def receive(self, peer, offer, now):
        for key in [key for key, entry in self.accepted.items() if entry.expires <= now]:
            entry = self.accepted.pop(key)
            self.stored.pop(entry.bundle, None)
        if (offer.sender, offer.recipient) != (peer, 2):
            return "wrong peer"
        if now >= offer.expires:
            return "expired"
        key = offer.sender, offer.sequence
        if key in self.accepted:
            return "acknowledged" if self.accepted[key] == offer else "conflict"
        if any(previous.bundle == offer.bundle for previous in self.accepted.values()):
            return "already stored"
        if len(self.stored) >= self.store_capacity or len(self.accepted) >= self.maximum_entries:
            return "capacity"
        # A production store must commit both changes before acknowledging.
        self.stored[offer.bundle] = offer.credits
        self.accepted[key] = offer
        return "acknowledged"


def check_admission_and_restart():
    offer = Offer(1, 2, 7, "observation-42", 2, 10)
    retained = ReceivingLedger(maximum_entries=1, store_capacity=1)

    def session(peer, message, now):
        return retained.receive(peer, message, now)

    assert session(3, offer, 1) == "wrong peer"
    assert session(1, offer, 2) == "acknowledged"
    assert session(1, replace(offer, credits=3), 3) == "conflict"
    assert session(3, replace(offer, sender=3), 4) == "already stored"
    assert session(1, replace(offer, sequence=8, bundle="observation-43"), 5) == "capacity"
    assert retained.stored.pop(offer.bundle) == 2  # Forwarded or spent before restart.

    def restarted_session(peer, message, now):
        return retained.receive(peer, message, now)

    assert restarted_session(1, offer, 9) == "acknowledged" and not retained.stored
    assert restarted_session(3, replace(offer, sender=3), 9) == "already stored"
    assert restarted_session(1, replace(offer, sequence=8, bundle="observation-43"), 9) == "capacity"
    assert restarted_session(1, offer, 10) == "expired"
    assert restarted_session(1, replace(offer, sequence=8, bundle="observation-43", expires=20), 10) == "acknowledged"
    volatile = ReceivingLedger(maximum_entries=1, store_capacity=1)
    assert volatile.receive(1, offer, 9) == "acknowledged" and volatile.stored[offer.bundle] == 2
    print("Peer, conflict, capacity, replay after onward transfer and retained restart controls passed")


def check_wire_control():
    header = struct.Struct("!BBHQQI")
    offer = header.pack(1, 1, 2, 7, 10, 59)
    acknowledgment = header.pack(1, 2, 2, 7, 10, 0)
    assert offer.hex() == "010100020000000000000007000000000000000a0000003b"
    assert acknowledgment.hex() == "010200020000000000000007000000000000000a00000000"
    assert header.unpack(offer) == (1, 1, 2, 7, 10, 59)
    assert header.unpack(acknowledgment) == (1, 2, 2, 7, 10, 0)
    print("Private offer and acknowledgment header vectors passed")


@dataclass(frozen=True)
class State:
    sender_credits: int = 2
    receiver_credits: int = 0
    admitted: bool = False
    confirmed: bool = False
    live: bool = True
    copies_in_flight: int = 1


def successors(state):
    if state.live and state.copies_in_flight < 2:
        yield replace(state, copies_in_flight=state.copies_in_flight + 1)
    if state.live:
        yield replace(state, live=False)  # Timeout stops new sends, not in-flight copies.
    if state.copies_in_flight:
        remaining = state.copies_in_flight - 1
        yield replace(state, copies_in_flight=remaining)  # Loss or store refusal.
        yield replace(state, copies_in_flight=remaining, receiver_credits=2, admitted=True)
    if state.admitted:
        yield replace(state, confirmed=True, live=False)


def main():
    initial = State()
    visited = {initial}
    pending = [initial]
    while pending:
        state = pending.pop()
        assert state.sender_credits + state.receiver_credits <= 4
        assert not state.confirmed or state.admitted
        for successor in successors(state):
            if successor not in visited:
                visited.add(successor)
                pending.append(successor)

    stranded = State(live=False, copies_in_flight=0)
    admitted_without_confirmation = replace(stranded, receiver_credits=2, admitted=True)
    assert stranded in visited and admitted_without_confirmation in visited
    assert State(receiver_credits=2, admitted=True, copies_in_flight=1) in visited
    # A local timeout cannot distinguish a lost offer from a lost reply.
    refunded = replace(admitted_without_confirmation, sender_credits=4)
    assert refunded.sender_credits + refunded.receiver_credits == 6
    print(f"{len(visited)} reachable states conserve four credits, and refunding gives six")
    check_admission_and_restart()
    check_wire_control()


if __name__ == "__main__":
    main()
