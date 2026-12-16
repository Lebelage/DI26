#include <di26/di26.hpp>

#include <array>
#include <atomic>
#include <cstddef>
#include <exception>
#include <iostream>
#include <latch>
#include <memory>
#include <stdexcept>
#include <string_view>
#include <thread>
#include <utility>
#include <variant>

namespace {
    using di::ServiceLifetimeType;

    void Check(bool condition, const char* message) {
        if (!condition) {
            throw std::runtime_error(message);
        }
    }

    template <class Action>
    void CheckLogicError(Action action, const char* expected) {
        try {
            action();
        } catch (const std::logic_error& error) {
            Check(std::string_view(error.what()) == expected, error.what());
            return;
        }
        throw std::runtime_error(expected);
    }

    template <class T>
    concept Logger = requires(T& logger) { logger.log(); };

    struct ConsoleLogger {
        void log() {}
    };

    struct SilentLogger {
        void log() {}
    };

    struct AppConfig {
        int port = 8080;
    };

    struct Worker {
        using ConstructorDependencies =
            di::ConstructorDependenciesByKey<di::RequirementKey<Logger>, di::TypeKey<AppConfig>>;

        Worker(std::shared_ptr<ConsoleLogger> logger, std::shared_ptr<AppConfig> config)
            : logger(std::move(logger)), config(std::move(config)) {}

        std::shared_ptr<ConsoleLogger> logger;
        std::shared_ptr<AppConfig> config;
    };

    void TestMixedDependencies() {
        const auto provider = di::RegistrationList<>::Create()
                                  .Add<Logger, SilentLogger, ServiceLifetimeType::Scoped>()
                                  .Add<Logger, ConsoleLogger>()
                                  .Add<AppConfig>()
                                  .Add<Worker, ServiceLifetimeType::Transient>()
                                  .Build()
                                  .BuildProvider();
        const auto scope = provider.CreateScope();
        const auto worker = scope.GetRequiredService<Worker>();
        const auto logger = provider.GetRequiredService<Logger>();
        const auto config = provider.GetRequiredService<AppConfig>();

        Check(worker && logger && worker->logger == logger, "Worker did not receive the singleton logger");
        Check(config && config->port == 8080 && worker->config == config,
              "Worker did not receive the registered AppConfig");

        const auto configs = scope.GetServices<AppConfig>();
        Check(configs.size() == 1 && std::get<0>(configs.front()) == config,
              "AppConfig did not resolve by type");
        const auto loggers = scope.GetServices<Logger>();
        Check(loggers.size() == 2 && loggers[0].index() == 0 && loggers[1].index() == 1 &&
                  std::get<1>(loggers[1]) == logger,
              "Loggers did not resolve in registration order");
    }

    struct Instance {};

    void TestLifetimes() {
        const auto provider = di::RegistrationList<>::Create()
                                  .Add<Instance>()
                                  .Add<Instance, ServiceLifetimeType::Transient>()
                                  .Add<Instance, ServiceLifetimeType::Scoped>()
                                  .Build()
                                  .BuildProvider();
        const auto scope = provider.CreateScope();
        const auto otherScope = provider.CreateScope();
        const auto first = scope.GetServices<Instance>();
        const auto again = scope.GetServices<Instance>();
        const auto other = otherScope.GetServices<Instance>();

        Check(first.size() == 3 && again.size() == 3 && other.size() == 3,
              "Expected an instance for each registration");
        Check(first[0] == again[0] && first[0] == other[0], "Singleton changed across scopes");
        Check(first[1] != again[1], "Transient was reused");
        Check(first[2] == again[2] && first[2] != other[2], "Scoped instance crossed scope boundaries");
        Check(scope.GetRequiredService<Instance>() == std::get<2>(first[2]),
              "GetRequiredService did not return the last registration");
    }

    template <ServiceLifetimeType Lifetime>
    struct CountedService {
        inline static std::atomic<int> created = 0;

        CountedService() {
            ++created;
        }
    };

    void TestConcurrentCachedServices() {
        using Singleton = CountedService<ServiceLifetimeType::Singleton>;
        using Scoped = CountedService<ServiceLifetimeType::Scoped>;
        const auto provider = di::RegistrationList<>::Create()
                                  .Add<Singleton>()
                                  .Add<Scoped, ServiceLifetimeType::Scoped>()
                                  .Build()
                                  .BuildProvider();
        const auto scope = provider.CreateScope();

        constexpr std::size_t WorkerCount = 4;
        std::latch ready(WorkerCount);
        std::latch start(1);
        std::array<std::shared_ptr<Singleton>, WorkerCount> singletons;
        std::array<std::shared_ptr<Scoped>, WorkerCount> scoped;
        std::array<std::jthread, WorkerCount> workers;
        try {
            for (std::size_t index = 0; index < WorkerCount; ++index) {
                workers[index] = std::jthread([&, index] {
                    ready.count_down();
                    start.wait();
                    singletons[index] = scope.GetRequiredService<Singleton>();
                    scoped[index] = scope.GetRequiredService<Scoped>();
                });
            }
        } catch (...) {
            start.count_down();
            throw;
        }

        ready.wait();
        start.count_down();
        for (auto& worker : workers) {
            worker.join();
        }
        for (std::size_t index = 0; index < WorkerCount; ++index) {
            Check(singletons[index] && singletons[index] == singletons.front(),
                  "Concurrent requests did not share the singleton");
            Check(scoped[index] && scoped[index] == scoped.front(),
                  "Concurrent requests in one scope did not share the scoped service");
        }
        Check(Singleton::created == 1 && Scoped::created == 1,
              "A cached service was constructed more than once concurrently");
    }

    void TestFactoryRetry() {
        const auto provider = di::RegistrationList<>::Create()
                                  .AddFactory<Logger, ConsoleLogger>([](const auto&) {
                                      static int attempts = 0;
                                      if (++attempts == 1) {
                                          throw std::logic_error("Factory failed");
                                      }
                                      return std::make_shared<ConsoleLogger>();
                                  })
                                  .Build()
                                  .BuildProvider();

        CheckLogicError([&] { (void)provider.GetRequiredService<Logger>(); }, "Factory failed");
        const auto logger = provider.GetRequiredService<Logger>();
        Check(logger && logger == provider.GetRequiredService<Logger>(),
              "A factory failure prevented caching a successful retry");
    }

    struct ConfiguredLogger {
        int port;
        void log() {}
    };

    void TestDeclaredFactoryDependency() {
        const auto provider = di::RegistrationList<>::Create()
                                  .AddFactory<Logger, ConfiguredLogger>(
                                      [](const auto& resolver) {
                                          const auto config = resolver.template GetRequiredService<AppConfig>();
                                          return std::make_shared<ConfiguredLogger>(config->port);
                                      },
                                      di::ConstructorDependenciesByKey<di::TypeKey<AppConfig>>{})
                                  .Add<AppConfig>()
                                  .Build()
                                  .BuildProvider();

        Check(provider.GetRequiredService<Logger>()->port == 8080,
              "Factory did not receive its declared dependency");
    }

    void TestScopedOwnership() {
        const auto provider = di::RegistrationList<>::Create()
                                  .Add<Instance, ServiceLifetimeType::Scoped>()
                                  .Build()
                                  .BuildProvider();
        std::weak_ptr<Instance> observed;
        {
            const auto scope = provider.CreateScope();
            observed = scope.GetRequiredService<Instance>();
            Check(!observed.expired(), "Scope did not own its cached service");
        }
        Check(observed.expired(), "Scoped service outlived its final owner");

        std::shared_ptr<Instance> retained;
        {
            const auto scope = provider.CreateScope();
            const auto copy = scope;
            retained = copy.GetRequiredService<Instance>();
            observed = retained;
            Check(retained == scope.GetRequiredService<Instance>(), "Copy did not share the original scope");
            Check(retained != scope.CreateScope().GetRequiredService<Instance>(),
                  "A new scope reused its parent's scoped service");
        }
        Check(!observed.expired(), "Retained shared pointer did not keep the scoped service alive");
        retained.reset();
        Check(observed.expired(), "Scoped service leaked after the final shared pointer was released");
    }

    struct CountingLogger {
        inline static int created = 0;

        CountingLogger() {
            ++created;
        }

        void log() {}
    };

    void TestRootScopeValidation() {
        const auto provider = di::RegistrationList<>::Create()
                                  .Add<Logger, CountingLogger>()
                                  .Add<Logger, SilentLogger, ServiceLifetimeType::Scoped>()
                                  .Build()
                                  .BuildProvider();

        CheckLogicError([&] { (void)provider.GetServices<Logger>(); }, "Scoped service requires a scope");
        Check(CountingLogger::created == 0, "A service was constructed before rejecting the root request");
        Check(provider.CreateScope().GetServices<Logger>().size() == 2 && CountingLogger::created == 1,
              "The scoped request did not resolve both loggers");
    }
} // namespace

int main() {
    try {
        TestMixedDependencies();
        TestLifetimes();
        TestConcurrentCachedServices();
        TestFactoryRetry();
        TestDeclaredFactoryDependency();
        TestScopedOwnership();
        TestRootScopeValidation();
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
