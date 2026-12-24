#pragma once
#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>
#include "router/NavigationRouter.h"
#include "navigation/BrowserNavigationController.h"
#include "browser/CefBrowserManager.h"

namespace phase75c {

// Bridges Phase75 NavigationRouter/Tickets (authoritative) to the existing
// Phase73E BrowserNavigationController/CEF browser instances.
// No second NavigationRouter is created.
class RebornNavigationBridge {
 public:
  RebornNavigationBridge(std::shared_ptr<phase75::NavigationRouter> router,
                         phase73e::BrowserNavigationController* nav,
                         phase73e::CefBrowserManager* manager);

  // Create a ticket via the authoritative router and navigate the CEF browser.
  // Returns ticket id on success, 0 on failure.
  uint64_t NavigateNewTicket(uint32_t browser_instance_id, const std::string& url, std::string* error);

  // Navigate an already-created ticket (Phase 7.5.3A BHO path).
  bool NavigateExistingTicket(uint64_t ticket_id, uint32_t browser_instance_id,
                              const std::string& url, std::string* error);

  bool CompleteTicket(uint64_t ticket_id);
  bool FailTicket(uint64_t ticket_id, const std::string& reason);

  std::shared_ptr<phase75::NavigationRouter> Router() const { return router_; }

 private:
  bool ExecuteOnCef(uint32_t browser_instance_id, const std::string& url, std::string* error);
  bool ValidateTicketForExecution(uint64_t ticket_id, uint32_t browser_instance_id,
                                  const std::string& url, std::string* error) const;

  std::shared_ptr<phase75::NavigationRouter> router_;
  phase73e::BrowserNavigationController* nav_ = nullptr; // not owned
  phase73e::CefBrowserManager* manager_ = nullptr;        // not owned
  mutable std::mutex mu_;
};

} // namespace phase75c
