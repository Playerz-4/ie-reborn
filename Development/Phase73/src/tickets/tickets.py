from __future__ import annotations

from dataclasses import dataclass
from datetime import datetime, timedelta, timezone
import secrets
from typing import Dict, Optional


@dataclass
class NavigationTicket:
    ticket_id: str
    tab_id: str
    renderer_id: str
    url: str
    created_at: datetime
    expires_at: datetime
    used: bool = False


class TicketStore:
    def __init__(self, ttl_seconds: int = 30) -> None:
        self.ttl = ttl_seconds
        self._tickets: Dict[str, NavigationTicket] = {}

    def _now(self) -> datetime:
        return datetime.now(timezone.utc)

    def issue(self, tab_id: str, renderer_id: str, url: str) -> NavigationTicket:
        if not tab_id or not renderer_id or not url:
            raise ValueError("tab_id, renderer_id, url required")
        now = self._now()
        t = NavigationTicket(
            ticket_id=secrets.token_urlsafe(24),
            tab_id=tab_id,
            renderer_id=renderer_id,
            url=url,
            created_at=now,
            expires_at=now + timedelta(seconds=self.ttl),
        )
        self._tickets[t.ticket_id] = t
        return t

    def consume(self, ticket_id: str, tab_id: str, renderer_id: str, url: str) -> NavigationTicket:
        t = self._tickets.get(ticket_id)
        if t is None:
            raise KeyError("unknown ticket")
        if t.used:
            raise ValueError("ticket replay")
        if self._now() >= t.expires_at:
            raise ValueError("ticket expired")
        if t.tab_id != tab_id or t.renderer_id != renderer_id or t.url != url:
            raise ValueError("ticket mismatch")
        t.used = True
        return t

    def expire(self) -> int:
        now = self._now()
        n = 0
        for t in self._tickets.values():
            if (not t.used) and now >= t.expires_at:
                # mark by leaving used False but expired; consume will reject
                n += 1
        return n
