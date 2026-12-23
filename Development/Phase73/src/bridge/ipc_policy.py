"""IPC policy (source-only).

Named pipes are per-user, per-session. This module validates message envelopes and
identity/ticket constraints. It does NOT implement OS pipe ACLs or real IPC.
"""

from __future__ import annotations

from dataclasses import dataclass
import time


@dataclass
class PipeIdentity:
    user_sid: str
    session_id: str
    tab_id: str
    renderer_id: str
    process_id: int


def build_pipe_name(prefix: str, user_sid: str, session_id: str, tab_id: str) -> str:
    # Per-user/session/tab pipe name. Real implementation must also enforce OS ACLs.
    safe = lambda s: "".join(ch for ch in (s or "") if ch.isalnum() or ch in ("-", "_"))
    return f"{prefix}\\reborn-{safe(user_sid)}-{safe(session_id)}-{safe(tab_id)}"


def validate_identity(expected: PipeIdentity, actual: PipeIdentity) -> None:
    if not expected.user_sid or expected.user_sid != actual.user_sid:
        raise ValueError("identity mismatch: user_sid")
    if not expected.session_id or expected.session_id != actual.session_id:
        raise ValueError("identity mismatch: session_id")
    if expected.tab_id != actual.tab_id:
        raise ValueError("identity mismatch: tab_id")
    if expected.renderer_id != actual.renderer_id:
        raise ValueError("identity mismatch: renderer_id")
    if expected.process_id <= 0 or actual.process_id != expected.process_id:
        raise ValueError("identity mismatch: process_id")


def validate_navigation_request(ticket: dict, *, tab_id: str, renderer_id: str, url: str, now: float | None = None) -> None:
    now = time.time() if now is None else now
    if not ticket:
        raise ValueError("ticket required")
    if ticket.get("used"):
        raise ValueError("ticket replay")
    if float(ticket.get("expires_at", 0)) <= now:
        raise ValueError("ticket expired")
    if ticket.get("tab_id") != tab_id:
        raise ValueError("ticket mismatch: tab_id")
    if ticket.get("renderer_id") != renderer_id:
        raise ValueError("ticket mismatch: renderer_id")
    if ticket.get("url") != url:
        raise ValueError("ticket mismatch: url")


class TimeoutGuard:
    def __init__(self, timeout_seconds: float):
        self.timeout_seconds = float(timeout_seconds)

    def timed_out(self, started_at: float, now: float | None = None) -> bool:
        now = time.time() if now is None else now
        return (now - started_at) >= self.timeout_seconds
