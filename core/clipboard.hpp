#pragma once
#include <string>

namespace gui {

class Clipboard {
public:
    virtual ~Clipboard() = default;
    virtual std::string getText() = 0;
    virtual void setText(const std::string& utf8) = 0;
};

} // namespace gui
