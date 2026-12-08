#!/usr/bin/env python3
"""Regression checks for the guest DirectDraw frame acknowledgement protocol."""

from pathlib import Path


def function_body(source: str, signature: str) -> str:
    start = source.find(signature)
    if start < 0:
        raise AssertionError(f"missing function: {signature}")
    opening = source.find("{", start)
    if opening < 0:
        raise AssertionError(f"missing function body: {signature}")
    depth = 0
    for index in range(opening, len(source)):
        if source[index] == "{":
            depth += 1
        elif source[index] == "}":
            depth -= 1
            if depth == 0:
                return source[opening + 1:index]
    raise AssertionError(f"unterminated function: {signature}")


def main() -> None:
    source = Path("xbox360/main.c").read_text(encoding="utf-8")
    present = function_body(
        source, "static void runtime_full_closure_guest_present("
    )
    poll = function_body(
        source, "static bool runtime_full_closure_poll_guest_frame("
    )

    assert "NtSetEvent(bridge->frame_ready_event, NULL)" in present
    assert "NtWaitForSingleObjectEx(" in present
    assert "bridge->frame_consumed_event" in present

    success_ack = poll.rfind(
        "NtSetEvent(bridge->frame_consumed_event, NULL)"
    )
    success_return = poll.rfind("return true;")
    assert success_ack >= 0, "render thread must acknowledge a consumed frame"
    assert success_return > success_ack, (
        "successful frame path must signal frame_consumed_event before return"
    )
    assert "FULL_CLOSURE_DDRAW_FRAME=ACK_SIGNAL_FAILED" in poll
    assert poll.find("*frame_received = true;") > success_ack

    print("guest DirectDraw frame handshake: PASS")


if __name__ == "__main__":
    main()
