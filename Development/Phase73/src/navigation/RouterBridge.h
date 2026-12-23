#pragma once
#include <string>
// Placeholder interface for C2/C++ routing bridge. Real implementation will connect
// NavigationRouter + TicketStore + VegaHost.
namespace reborn::bridge {
struct RouteRequest { std::wstring tab_id; std::wstring url; };
}
