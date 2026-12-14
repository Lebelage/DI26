#include "ServiceCollection.hpp"

#include <iostream>
#include <ostream>

template <class T>
concept Logger = requires(T& logger) { logger.log(); };

class ConsoleLogger {
    public:
    void log(){
        std::cout << "Hello betch!\n";
    }
};

class SilentLogger {
public:
    void log() {
        std::cout << "Hello betch! shhhhhh!\n";
    }
};

int main() {
    auto collection = std::make_unique<di::ServiceCollection>();

    collection->AddSingleton<Logger, ConsoleLogger, SilentLogger>();
}
