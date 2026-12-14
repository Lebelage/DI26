export module greeting;

import std;

export constexpr std::string_view greeting() {
    return "Hello, World!";
}
