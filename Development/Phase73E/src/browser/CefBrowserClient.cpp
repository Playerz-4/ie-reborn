#include "browser/CefBrowserClient.h"

#include <utility>

#ifdef _WIN32
#include <windows.h>
#endif

#include "browser/CefBrowserDiagnostics.h"

namespace phase73e {
namespace {

CefCallbackDiagnostic MakeDiagnostic(const char* event,
                                     const std::shared_ptr<CefBrowserInstance>& instance,
                                     CefRefPtr<CefBrowser> browser) {
  CefCallbackDiagnostic d;
  d.event = event;
  if (instance) d.manager_instance_id = instance->Snapshot().instance_id;
  if (browser) d.cef_browser_id = browser->GetIdentifier();
  return d;
}

void Emit(const CefCallbackDiagnostic& d) { EmitCefCallbackDiagnostic(d); }

}  // namespace

CefBrowserClient::CefBrowserClient(std::shared_ptr<CefBrowserInstance> instance)
    : instance_(std::move(instance)) {}

void CefBrowserClient::OnAfterCreated(CefRefPtr<CefBrowser> browser) {
  if (instance_) {
    instance_->MarkCreated(browser);
  }
#ifdef _WIN32
  // Ensure the embedded CEF child is above legacy IE sibling surfaces (e.g. Internet Explorer_Server)
  // within the same content container, without destroying or modifying the IE window.
  if (browser && browser->GetHost()) {
    HWND cefHwnd = browser->GetHost()->GetWindowHandle();
    if (cefHwnd && IsWindow(cefHwnd)) {
      SetWindowPos(cefHwnd, HWND_TOP, 0, 0, 0, 0,
                   SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
    }
  }
#endif
  auto d = MakeDiagnostic("OnAfterCreated", instance_, browser);
  if (instance_) d.cef_browser_id = instance_->Snapshot().browser_id;
  Emit(d);
}

bool CefBrowserClient::DoClose(CefRefPtr<CefBrowser> /*browser*/) {
  if (instance_) {
    instance_->MarkClosing();
  }
  return false;
}

void CefBrowserClient::OnBeforeClose(CefRefPtr<CefBrowser> browser) {
  if (instance_) {
    instance_->MarkClosed();
  }
  Emit(MakeDiagnostic("OnBeforeClose", instance_, browser));
}

bool CefBrowserClient::OnBeforeBrowse(CefRefPtr<CefBrowser> browser,
                                      CefRefPtr<CefFrame> frame,
                                      CefRefPtr<CefRequest> request,
                                      bool /*user_gesture*/,
                                      bool /*is_redirect*/) {
  auto d = MakeDiagnostic("OnBeforeBrowse", instance_, browser);
  if (frame) d.frame_id = frame->GetIdentifier().ToString();
  if (request) d.url = request->GetURL().ToString();
  else if (frame) d.url = frame->GetURL().ToString();
  Emit(d);
  return false;  // never cancel; diagnostic observation only
}

void CefBrowserClient::OnLoadingStateChange(CefRefPtr<CefBrowser> browser,
                                            bool isLoading,
                                            bool canGoBack,
                                            bool canGoForward) {
  if (!instance_) return;
  instance_->OnLoadingStateChange(isLoading, canGoBack, canGoForward);
  auto d = MakeDiagnostic("OnLoadingStateChange", instance_, browser);
  d.has_loading_state = true;
  d.is_loading = isLoading;
  Emit(d);
}

void CefBrowserClient::OnLoadStart(CefRefPtr<CefBrowser> browser,
                                   CefRefPtr<CefFrame> frame,
                                   CefLoadHandler::TransitionType /*transition_type*/) {
  if (!instance_ || !frame || !frame->IsMain()) return;
  instance_->OnLoadStart(frame->GetURL().ToString());
  auto d = MakeDiagnostic("OnLoadStart", instance_, browser);
  d.frame_id = frame->GetIdentifier().ToString();
  d.url = frame->GetURL().ToString();
  Emit(d);
}

void CefBrowserClient::OnLoadEnd(CefRefPtr<CefBrowser> browser,
                                 CefRefPtr<CefFrame> frame,
                                 int httpStatusCode) {
  if (!instance_ || !frame || !frame->IsMain()) return;
  instance_->OnLoadEnd(frame->GetURL().ToString(), httpStatusCode);
  auto d = MakeDiagnostic("OnLoadEnd", instance_, browser);
  d.frame_id = frame->GetIdentifier().ToString();
  d.url = frame->GetURL().ToString();
  d.has_http_status = true;
  d.http_status = httpStatusCode;
  Emit(d);
}

void CefBrowserClient::OnLoadError(CefRefPtr<CefBrowser> browser,
                                   CefRefPtr<CefFrame> frame,
                                   ErrorCode errorCode,
                                   const CefString& errorText,
                                   const CefString& failedUrl) {
  if (!instance_ || !frame || !frame->IsMain()) return;
  // ERR_ABORTED (-3) is expected for intentional stop/cancel.
  if (errorCode == ERR_ABORTED) {
    instance_->OnLoadEnd(failedUrl.ToString(), 0);
    auto d = MakeDiagnostic("OnLoadEnd", instance_, browser);
    d.frame_id = frame->GetIdentifier().ToString();
    d.url = failedUrl.ToString();
    d.has_http_status = true;
    d.http_status = 0;
    Emit(d);
    return;
  }
  instance_->OnLoadError(failedUrl.ToString(), errorText.ToString());
  auto d = MakeDiagnostic("OnLoadError", instance_, browser);
  d.frame_id = frame->GetIdentifier().ToString();
  d.url = failedUrl.ToString();
  d.has_error_code = true;
  d.error_code = static_cast<int>(errorCode);
  d.error_text = errorText.ToString();
  Emit(d);
}

void CefBrowserClient::OnTitleChange(CefRefPtr<CefBrowser> browser, const CefString& title) {
  if (!instance_) return;
  instance_->OnTitleChange(title.ToString());
  auto d = MakeDiagnostic("OnTitleChange", instance_, browser);
  d.title = title.ToString();
  Emit(d);
}

}  // namespace phase73e


