#include <di26/di26.hpp>

using di::ConstructorDependenciesByKey;
using di::RegistrationList;
using di::ServiceLifetimeType;
using di::TypeKey;

#if defined(DI26_TEST_MISSING_DEPENDENCY)
struct MissingService {};

struct Worker {
    using ConstructorDependencies = ConstructorDependenciesByKey<TypeKey<MissingService>>;
    explicit Worker(std::shared_ptr<MissingService>) {}
    void run() {}
};

struct ReplacementWorker {
    void run() {}
};

template <class T>
concept Runnable = requires(T& service) { service.run(); };

int main() {
    (void)RegistrationList<>::Create()
        .Add<Runnable, Worker>()
        .Add<Runnable, ReplacementWorker>()
        .Build()
        .BuildProvider();
}
#elif defined(DI26_TEST_CYCLE)
struct CycleB;

struct CycleA {
    using ConstructorDependencies = ConstructorDependenciesByKey<TypeKey<CycleB>>;
    explicit CycleA(std::shared_ptr<CycleB>) {}
};

struct CycleB {
    using ConstructorDependencies = ConstructorDependenciesByKey<TypeKey<CycleA>>;
    explicit CycleB(std::shared_ptr<CycleA>) {}
};

int main() {
    (void)RegistrationList<>::Create().Add<CycleA>().Add<CycleB>().Build().BuildProvider();
}
#elif defined(DI26_TEST_SCOPE_INVERSION)
struct RequestContext {};

struct Worker {
    using ConstructorDependencies = ConstructorDependenciesByKey<TypeKey<RequestContext>>;
    explicit Worker(std::shared_ptr<RequestContext>) {}
};

struct Scheduler {
    void start() {}
};

template <class T>
concept Startable = requires(T& service) { service.start(); };

int main() {
    (void)RegistrationList<>::Create()
        .AddFactory<Startable, Scheduler>(
            [](const auto& resolver) {
                (void)resolver.template GetRequiredService<Worker>();
                return std::make_shared<Scheduler>();
            },
            ConstructorDependenciesByKey<TypeKey<Worker>>{})
        .Add<Worker, ServiceLifetimeType::Transient>()
        .Add<RequestContext, ServiceLifetimeType::Scoped>()
        .Build()
        .BuildProvider();
}
#elif defined(DI26_TEST_INVALID_CONSTRUCTOR)
struct Worker {
    explicit Worker(int) {}
};

int main() {
    (void)RegistrationList<>::Create().Add<Worker>().Build().BuildProvider();
}
#elif defined(DI26_TEST_UNDECLARED_FACTORY_DEPENDENCY)
struct Configuration {};

struct Worker {
    void run() {}
};

template <class T>
concept Runnable = requires(T& service) { service.run(); };

int main() {
    (void)RegistrationList<>::Create()
        .Add<Configuration>()
        .AddFactory<Runnable, Worker>([](const auto& resolver) {
            (void)resolver.template GetRequiredService<Configuration>();
            return std::make_shared<Worker>();
        })
        .Build()
        .BuildProvider();
}
#endif
