module;

#include <string_view>

export module greeting;

export constexpr std::string_view greeting() {
    return "Hello, World!";
}
