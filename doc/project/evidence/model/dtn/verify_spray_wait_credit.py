# SPDX-License-Identifier: LGPL-3.0-or-later

"""Bounded fault exploration for one irrevocably debited Spray-and-Wait offer."""

from dataclasses import dataclass, replace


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


if __name__ == "__main__":
    main()
