#include "browser/CefBrowserClient.h"

#include <utility>

namespace phase73e {

CefBrowserClient::CefBrowserClient(std::shared_ptr<CefBrowserInstance> instance)
    : instance_(std::move(instance)) {}

void CefBrowserClient::OnAfterCreated(CefRefPtr<CefBrowser> browser) {
  if (instance_) {
    instance_->MarkCreated(browser);
  }
}

bool CefBrowserClient::DoClose(CefRefPtr<CefBrowser> /*browser*/) {
  if (instance_) {
    instance_->MarkClosing();
  }
  return false;
}

void CefBrowserClient::OnBeforeClose(CefRefPtr<CefBrowser> /*browser*/) {
  if (instance_) {
    instance_->MarkClosed();
  }
}

void CefBrowserClient::OnLoadingStateChange(CefRefPtr<CefBrowser> /*browser*/,
                                            bool isLoading,
                                            bool canGoBack,
                                            bool canGoForward) {
  if (!instance_) return;
  instance_->OnLoadingStateChange(isLoading, canGoBack, canGoForward);
}

void CefBrowserClient::OnLoadStart(CefRefPtr<CefBrowser> /*browser*/,
                                   CefRefPtr<CefFrame> frame,
                                   CefLoadHandler::TransitionType /*transition_type*/) {
  if (!instance_ || !frame || !frame->IsMain()) return;
  instance_->OnLoadStart(frame->GetURL().ToString());
}

void CefBrowserClient::OnLoadEnd(CefRefPtr<CefBrowser> /*browser*/,
                                 CefRefPtr<CefFrame> frame,
                                 int httpStatusCode) {
  if (!instance_ || !frame || !frame->IsMain()) return;
  instance_->OnLoadEnd(frame->GetURL().ToString(), httpStatusCode);
}

void CefBrowserClient::OnLoadError(CefRefPtr<CefBrowser> /*browser*/,
                                   CefRefPtr<CefFrame> frame,
                                   ErrorCode errorCode,
                                   const CefString& errorText,
                                   const CefString& failedUrl) {
  if (!instance_ || !frame || !frame->IsMain()) return;
  // ERR_ABORTED (-3) is expected for intentional stop/cancel.
  if (errorCode == ERR_ABORTED) {
    instance_->OnLoadEnd(failedUrl.ToString(), 0);
    return;
  }
  instance_->OnLoadError(failedUrl.ToString(), errorText.ToString());
}

void CefBrowserClient::OnTitleChange(CefRefPtr<CefBrowser> /*browser*/, const CefString& title) {
  if (!instance_) return;
  instance_->OnTitleChange(title.ToString());
}

}  // namespace phase73e
