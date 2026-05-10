#pragma once
#include "event.hpp"

namespace gui::platform {

class EventDecoder {
public:
    static Event decodeNS(void* ns_event, void* view);
};

} // namespace gui::platform
