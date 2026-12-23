from __future__ import annotations

from dataclasses import dataclass
from typing import Any, Dict


ALLOWED_TYPES = {
    "NAVIGATE", "BACK", "FORWARD", "REFRESH", "STOP",
    "URL_CHANGED", "TITLE_CHANGED", "LOAD_STARTED", "LOAD_FINISHED", "LOAD_FAILED",
    "POPUP_REQUEST", "DOWNLOAD_REQUEST",
}


@dataclass
class BridgeMessage:
    type: str
    tab_id: str
    renderer_id: str
    payload: Dict[str, Any]


def validate_message(msg: Dict[str, Any]) -> BridgeMessage:
    if not isinstance(msg, dict):
        raise ValueError("message must be object")
    mtype = msg.get("type")
    tab_id = msg.get("tab_id")
    renderer_id = msg.get("renderer_id")
    payload = msg.get("payload", {})
    if mtype not in ALLOWED_TYPES:
        raise ValueError("unknown message type")
    if not isinstance(tab_id, str) or not tab_id:
        raise ValueError("tab_id required")
    if not isinstance(renderer_id, str) or not renderer_id:
        raise ValueError("renderer_id required")
    if not isinstance(payload, dict):
        raise ValueError("payload must be object")
    if mtype == "NAVIGATE":
        url = payload.get("url")
        if not isinstance(url, str) or not url:
            raise ValueError("NAVIGATE requires payload.url")
    if mtype == "URL_CHANGED":
        if not isinstance(payload.get("url"), str):
            raise ValueError("URL_CHANGED requires payload.url")
    if mtype == "TITLE_CHANGED":
        if not isinstance(payload.get("title"), str):
            raise ValueError("TITLE_CHANGED requires payload.title")
    return BridgeMessage(type=mtype, tab_id=tab_id, renderer_id=renderer_id, payload=payload)
