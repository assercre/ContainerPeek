#pragma once
#include <cstdint>

namespace peek::village {
struct ResidentKey {
    uint64_t runtime{};
    int64_t id{};
    bool operator==(ResidentKey const&)const=default;
};
}
