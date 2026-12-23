from __future__ import annotations

from dataclasses import dataclass
from urllib.parse import quote_plus


@dataclass
class RouteResult:
    action: str  # "navigate" | "search" | "ignore"
    url: str
    reason: str


class NavigationRouter:
    """Per-tab URL/search routing for ReB0rn Phase 7.3 (logic prototype)."""

    SEARCH_PREFIX = "https://www.bing.com/search?q="

    def __init__(self) -> None:
        self._last_by_tab: dict[str, str] = {}

    def normalize(self, raw: str) -> str:
        s = (raw or "").strip()
        if not s:
            return ""
        lower = s.lower()
        if lower.startswith("about:") or lower.startswith("javascript:") or lower.startswith("res://"):
            return s
        if "://" in s:
            return s
        # domain/localhost heuristic
        if " " not in s and ("." in s or lower.startswith("localhost")):
            return "https://" + s
        # search query
        return self.SEARCH_PREFIX + quote_plus(s)

    def is_supported_for_vega(self, url: str) -> bool:
        lower = (url or "").lower()
        return lower.startswith("http://") or lower.startswith("https://") or lower.startswith("file://")

    def classify(self, raw: str) -> RouteResult:
        s = (raw or "").strip()
        if not s:
            return RouteResult("ignore", "", "empty")
        lower = s.lower()
        if lower.startswith("javascript:") or lower.startswith("vbscript:"):
            return RouteResult("ignore", s, "script-url")
        if lower.startswith("about:blank"):
            return RouteResult("ignore", s, "about-blank")
        if lower.startswith("res://"):
            return RouteResult("ignore", s, "ie-resource")
        normalized = self.normalize(s)
        if not self.is_supported_for_vega(normalized):
            return RouteResult("ignore", normalized, "unsupported-scheme")
        # if input looked like search (no scheme, not a domain-like token)
        is_domain_like = ("://" not in s) and (" " not in s) and ("." in s or lower.startswith("localhost"))
        if ("://" not in s) and (not is_domain_like):
            return RouteResult("search", normalized, "bing-search")
        return RouteResult("navigate", normalized, "supported-url")

    def route_for_tab(self, tab_id: str, raw: str) -> RouteResult:
        r = self.classify(raw)
        if r.action == "ignore":
            return r
        last = self._last_by_tab.get(tab_id)
        if last == r.url:
            return RouteResult("ignore", r.url, "duplicate")
        self._last_by_tab[tab_id] = r.url
        return r

    def mark_loaded(self, tab_id: str, url: str) -> None:
        if tab_id and url:
            self._last_by_tab[tab_id] = url
