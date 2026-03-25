// Copyright (C) Microsoft Corporation. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "BrowserWindow.h"
#include "Tab.h"

using namespace Microsoft::WRL;

std::unique_ptr<Tab> Tab::CreateNewTab(HWND hWnd, size_t id)
{
    std::unique_ptr<Tab> tab = std::make_unique<Tab>();

    tab->m_parentHWnd = hWnd;
    tab->m_tabId = id;
    tab->SetMessageBroker();

    return tab;
}

HRESULT Tab::Init(ICoreWebView2Environment* env, bool shouldBeActive)
{
    m_activateWhenReady = shouldBeActive;
    HWND parentHWnd = m_parentHWnd;
    size_t tabId = m_tabId;

    return env->CreateCoreWebView2Controller(m_parentHWnd, Callback<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler>(
        [parentHWnd, tabId, shouldBeActive](HRESULT result, ICoreWebView2Controller* host) -> HRESULT {
        if (!SUCCEEDED(result))
        {
            OutputDebugString(L"Tab WebView creation failed\n");
            return result;
        }
        BrowserWindow* browserWindow = BrowserWindow::GetFromWindow(parentHWnd);
        if (browserWindow == nullptr)
        {
            return S_OK;
        }

        Tab* tab = browserWindow->GetTab(tabId);
        if (tab == nullptr)
        {
            return S_OK;
        }

        tab->m_contentController = host;
        BrowserWindow::CheckFailure(tab->m_contentController->get_CoreWebView2(&tab->m_contentWebView), L"");
        RETURN_IF_FAILED(tab->m_contentWebView->add_WebMessageReceived(tab->m_messageBroker.Get(), &tab->m_messageBrokerToken));

        // Register event handler for history change
        RETURN_IF_FAILED(tab->m_contentWebView->add_HistoryChanged(Callback<ICoreWebView2HistoryChangedEventHandler>(
            [parentHWnd, tabId](ICoreWebView2* webview, IUnknown* args) -> HRESULT
        {
            BrowserWindow* browserWindow = BrowserWindow::GetFromWindow(parentHWnd);
            if (browserWindow == nullptr || browserWindow->GetTab(tabId) == nullptr)
            {
                return S_OK;
            }

            BrowserWindow::CheckFailure(browserWindow->HandleTabHistoryUpdate(tabId, webview), L"Can't update go back/forward buttons.");

            return S_OK;
        }).Get(), &tab->m_historyUpdateForwarderToken));

        // Register event handler for source change
        RETURN_IF_FAILED(tab->m_contentWebView->add_SourceChanged(Callback<ICoreWebView2SourceChangedEventHandler>(
            [parentHWnd, tabId](ICoreWebView2* webview, ICoreWebView2SourceChangedEventArgs* args) -> HRESULT
        {
            BrowserWindow* browserWindow = BrowserWindow::GetFromWindow(parentHWnd);
            if (browserWindow == nullptr || browserWindow->GetTab(tabId) == nullptr)
            {
                return S_OK;
            }

            BrowserWindow::CheckFailure(browserWindow->HandleTabURIUpdate(tabId, webview), L"Can't update address bar");

            return S_OK;
        }).Get(), &tab->m_uriUpdateForwarderToken));

        RETURN_IF_FAILED(tab->m_contentWebView->add_NavigationStarting(Callback<ICoreWebView2NavigationStartingEventHandler>(
            [parentHWnd, tabId](ICoreWebView2* webview, ICoreWebView2NavigationStartingEventArgs* args) -> HRESULT
        {
            BrowserWindow* browserWindow = BrowserWindow::GetFromWindow(parentHWnd);
            if (browserWindow == nullptr || browserWindow->GetTab(tabId) == nullptr)
            {
                return S_OK;
            }

            BrowserWindow::CheckFailure(browserWindow->HandleTabNavStarting(tabId, webview), L"Can't update reload button");

            return S_OK;
        }).Get(), &tab->m_navStartingToken));

        RETURN_IF_FAILED(tab->m_contentWebView->add_NavigationCompleted(Callback<ICoreWebView2NavigationCompletedEventHandler>(
            [parentHWnd, tabId](ICoreWebView2* webview, ICoreWebView2NavigationCompletedEventArgs* args) -> HRESULT
        {
            BrowserWindow* browserWindow = BrowserWindow::GetFromWindow(parentHWnd);
            if (browserWindow == nullptr || browserWindow->GetTab(tabId) == nullptr)
            {
                return S_OK;
            }

            BrowserWindow::CheckFailure(browserWindow->HandleTabNavCompleted(tabId, webview, args), L"Can't udpate reload button");
            return S_OK;
        }).Get(), &tab->m_navCompletedToken));

        // Enable listening for security events to update secure icon
        RETURN_IF_FAILED(tab->m_contentWebView->CallDevToolsProtocolMethod(L"Security.enable", L"{}", nullptr));

        BrowserWindow::CheckFailure(tab->m_contentWebView->GetDevToolsProtocolEventReceiver(L"Security.securityStateChanged", &tab->m_securityStateChangedReceiver), L"");

        // Forward security status updates to browser
        RETURN_IF_FAILED(tab->m_securityStateChangedReceiver->add_DevToolsProtocolEventReceived(Callback<ICoreWebView2DevToolsProtocolEventReceivedEventHandler>(
            [parentHWnd, tabId](ICoreWebView2* webview, ICoreWebView2DevToolsProtocolEventReceivedEventArgs* args) -> HRESULT
        {
            BrowserWindow* browserWindow = BrowserWindow::GetFromWindow(parentHWnd);
            if (browserWindow == nullptr || browserWindow->GetTab(tabId) == nullptr)
            {
                return S_OK;
            }

            BrowserWindow::CheckFailure(browserWindow->HandleTabSecurityUpdate(tabId, webview, args), L"Can't udpate security icon");
            return S_OK;
        }).Get(), &tab->m_securityUpdateToken));

        RETURN_IF_FAILED(tab->m_contentWebView->Navigate(L"https://www.bing.com"));
        browserWindow->HandleTabCreated(tabId, shouldBeActive);

        return S_OK;
    }).Get());
}

void Tab::SetMessageBroker()
{
    HWND parentHWnd = m_parentHWnd;
    size_t tabId = m_tabId;
    m_messageBroker = Callback<ICoreWebView2WebMessageReceivedEventHandler>(
        [parentHWnd, tabId](ICoreWebView2* webview, ICoreWebView2WebMessageReceivedEventArgs* eventArgs) -> HRESULT
    {
        BrowserWindow* browserWindow = BrowserWindow::GetFromWindow(parentHWnd);
        if (browserWindow == nullptr || browserWindow->GetTab(tabId) == nullptr)
        {
            return S_OK;
        }

        BrowserWindow::CheckFailure(browserWindow->HandleTabMessageReceived(tabId, webview, eventArgs), L"");

        return S_OK;
    });
}

HRESULT Tab::ResizeWebView()
{
    if (!m_contentController)
    {
        return HRESULT_FROM_WIN32(ERROR_INVALID_STATE);
    }

    RECT bounds;
    GetClientRect(m_parentHWnd, &bounds);

    BrowserWindow* browserWindow = BrowserWindow::GetFromWindow(m_parentHWnd);
    if (browserWindow == nullptr)
    {
        return HRESULT_FROM_WIN32(ERROR_INVALID_STATE);
    }

    bounds.top += browserWindow->GetDPIAwareBound(BrowserWindow::c_uiBarHeight);

    return m_contentController->put_Bounds(bounds);
}

bool Tab::IsInitialized() const
{
    return m_contentController != nullptr && m_contentWebView != nullptr;
}

bool Tab::ShouldActivateWhenReady() const
{
    return m_activateWhenReady;
}

void Tab::SetActivateWhenReady(bool shouldActivate)
{
    m_activateWhenReady = shouldActivate;
}
