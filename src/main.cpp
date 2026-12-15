#include "TypedServiceProvider.hpp"

#include <concepts>
#include <iostream>
#include <stdexcept>
#include <tuple>
#include <type_traits>
#include <variant>

template <class T>
concept Logger = requires(T& logger) { logger.log(); };

class ConsoleLogger {
public:
    void log() {
        std::cout << "Hello batch!\n";
    }
};

class SilentLogger {
public:
    void log() {
        std::cout << "Hello batch! shhhhhh!\n";
    }
};

int main() {

    constexpr auto registrations = di::RegistrationList<>::Create()
                                       .Add<Logger, ConsoleLogger>()
                                       .Add<Logger, SilentLogger, di::ServiceLifetimeType::Scoped>()
                                       .Build();

    constexpr auto a = registrations.MatchingIndices<Logger>();



    // using di26::Registration;
    // using di26::ServiceLifetime;
    //
    // constexpr auto registrations = std::tuple{
    //     Registration<Logger, ConsoleLogger>{},
    //     Registration<std::copyable, int>{},
    //     Registration<Logger, SilentLogger, ServiceLifetime::Transient>{},
    //     Registration<Logger, SilentLogger, ServiceLifetime::Scoped>{},
    // };
    // const auto provider = di26::BuildProvider(registrations);
    // const auto scope = provider.CreateScope();
    // const auto otherScope = provider.CreateScope();
    //
    // const auto services = scope.GetServices<Logger>();
    // const auto sameScopeServices = scope.GetServices<Logger>();
    // const auto otherScopeServices = otherScope.GetServices<Logger>();
    // using LoggerVariant = std::remove_cvref_t<decltype(services)>::value_type;
    // static_assert(std::same_as<LoggerVariant, di::ServiceVariant<ConsoleLogger, SilentLogger,
    // SilentLogger>>);
    //
    // if (services.size() != 3 || services[0].index() != 0 || services[1].index() != 1 ||
    //     services[2].index() != 2) {
    //     std::cerr << "GetServices did not return the loggers in registration order.\n";
    //     return 1;
    // }
    //
    // if (services[0] != sameScopeServices[0] || services[0] != otherScopeServices[0] ||
    //     services[1] == sameScopeServices[1] || services[2] != sameScopeServices[2] ||
    //     services[2] == otherScopeServices[2]) {
    //     std::cerr << "Service instances did not follow their registered lifetimes.\n";
    //     return 1;
    // }
    //
    // if (scope.GetRequiredService<Logger>() != std::get<2>(services.back())) {
    //     std::cerr << "GetRequiredService did not return the last registered logger.\n";
    //     return 1;
    // }
    //
    // if (!di26::BuildProvider(std::tuple{}).GetServices<Logger>().empty()) {
    //     std::cerr << "An empty provider returned loggers.\n";
    //     return 1;
    // }
    //
    // try {
    //     (void)provider.GetServices<Logger>();
    //     std::cerr << "The root provider resolved a scoped logger.\n";
    //     return 1;
    // } catch (const std::logic_error&) {
    // }
    //
    // for (const auto& service : services) {
    //     std::visit([](const auto& logger) { logger->log(); }, service);
    // }
    //
    // std::cout << "TypedServiceProvider checks passed.\n";
}
