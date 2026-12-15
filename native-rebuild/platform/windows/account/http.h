#pragma once
#include "core/account/ports.h"
#include <windows.h>
namespace kongdesktop::platform::windows::account {
bool MayRetryDirect(DWORD error) noexcept;
class WinHttpTransport final : public kongdesktop::account::ITransport {
public:
    kongdesktop::account::HttpResponse Send(const kongdesktop::account::HttpRequest&, const kongdesktop::account::Cancellation&) override;
};
}
