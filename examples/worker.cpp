#include <di26/di26.hpp>

#include <iostream>
#include <memory>
#include <utility>

template <class T>
concept Logger = requires(T& logger) { logger.log(); };

class ConsoleLogger {
public:
    void log() {
        std::cout << "Worker started\n";
    }
};

struct AppConfig {
    int port = 8080;
};

template <class T>
concept Runnable = requires(T& worker) { worker.run(); };

class Worker {
public:
    using ConstructorDependencies =
        di::ConstructorDependenciesByKey<di::RequirementKey<Logger>, di::TypeKey<AppConfig>>;

    Worker(std::shared_ptr<ConsoleLogger> logger, std::shared_ptr<AppConfig> config)
        : logger_(std::move(logger)), config_(std::move(config)) {}

    void run() {
        logger_->log();
        std::cout << "Worker port: " << config_->port << '\n';
    }

private:
    std::shared_ptr<ConsoleLogger> logger_;
    std::shared_ptr<AppConfig> config_;
};

int main() {
    constexpr auto registrations = di::RegistrationList<>::Create()
                                       .Add<Logger, ConsoleLogger>()
                                       .Add<Runnable, Worker, di::ServiceLifetimeType::Transient>()
                                       .Add<AppConfig>()
                                       .Build();

    const auto provider = registrations.BuildProvider();
    provider.GetRequiredService<Runnable>()->run();
}
