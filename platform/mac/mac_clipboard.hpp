#pragma once
#include "clipboard.hpp"

namespace gui::platform {

class MacClipboard : public Clipboard {
public:
    std::string getText() override;
    void setText(const std::string& utf8) override;
};

} // namespace gui::platform
