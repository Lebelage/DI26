#include <di26/di26.hpp>

#ifdef DI26_BENCHMARK_BOOST_DI
#include <boost/di.hpp>
#if __has_include(<boost/di/extension/scopes/shared.hpp>)
#include <boost/di/extension/scopes/shared.hpp>
#define DI26_BENCHMARK_BOOST_SHARED
#endif
#endif

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <exception>
#include <iomanip>
#include <iostream>
#include <latch>
#include <memory>
#include <stdexcept>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

namespace {
    constexpr std::size_t Iterations = 1'000'000;
    constexpr std::size_t WarmupIterations = 100'000;
    constexpr auto WarmupDuration = std::chrono::milliseconds(200);
    constexpr std::size_t Samples = 7;
    constexpr std::size_t ServiceValue = 7;

    struct Singleton {
        Singleton() : value(ServiceValue) {}

        std::size_t Value() const { return value; }
        std::size_t value;
    };

    struct Scoped {
        Scoped() : value(ServiceValue) {}

        std::size_t Value() const { return value; }
        std::size_t value;
    };

    struct Transient {
        using ConstructorDependencies = di::ConstructorDependenciesByKey<di::TypeKey<Singleton>>;

        explicit Transient(std::shared_ptr<Singleton> dependency)
            : dependency(std::move(dependency)) {}

        std::size_t Value() const { return dependency->Value(); }

        std::shared_ptr<Singleton> dependency;
    };

    template <class Resolve>
    double TimeSample(const Resolve& resolve, std::size_t threads, std::size_t iterations) {
        std::latch ready(static_cast<std::ptrdiff_t>(threads));
        std::latch start(1);
        std::latch finished(static_cast<std::ptrdiff_t>(threads));
        std::vector<std::size_t> checksums(threads);
        std::vector<std::jthread> workers;
        workers.reserve(threads);

        try {
            for (std::size_t index = 0; index < threads; ++index) {
                workers.emplace_back([&, index] {
                    ready.count_down();
                    start.wait();
                    std::size_t checksum = 0;
                    for (std::size_t iteration = 0; iteration < iterations; ++iteration) {
                        checksum += resolve()->Value();
                    }
                    checksums[index] = checksum;
                    finished.count_down();
                });
            }
        } catch (...) {
            start.count_down();
            throw;
        }

        ready.wait();
        const auto began = std::chrono::steady_clock::now();
        start.count_down();
        finished.wait();
        const auto elapsed = std::chrono::steady_clock::now() - began;

        for (const auto checksum : checksums) {
            if (checksum != iterations * ServiceValue) {
                throw std::runtime_error("Unexpected service value");
            }
        }
        return std::chrono::duration<double, std::nano>(elapsed).count() /
               static_cast<double>(iterations * threads);
    }

    template <class Resolve>
    void Report(std::string_view scenario, const Resolve& resolve, std::size_t threads) {
        const auto warmupStart = std::chrono::steady_clock::now();
        do {
            (void)TimeSample(resolve, threads, WarmupIterations);
        } while (std::chrono::steady_clock::now() - warmupStart < WarmupDuration);

        std::array<double, Samples> timings{};
        for (auto& sample : timings) {
            sample = TimeSample(resolve, threads, Iterations);
        }
        std::sort(timings.begin(), timings.end());
        std::cout << scenario << ',' << threads << ',' << threads * Iterations << ',' << std::fixed
                  << std::setprecision(1) << timings[Samples / 2] << '\n';
    }
} // namespace

int main() {
    try {
        std::cout << "scenario,threads,operations_per_sample,median_ns_per_op\n";
#ifdef DI26_BENCHMARK_BOOST_DI
        namespace boost_di = boost::di;
        const auto injector = boost_di::make_injector(
            boost_di::bind<Singleton>().in(boost_di::singleton),
            boost_di::bind<Transient>().in(boost_di::unique));
        const auto singleton = [&] { return injector.create<std::shared_ptr<Singleton>>(); };
        const auto transient = [&] { return injector.create<std::shared_ptr<Transient>>(); };
        Report("singleton", singleton, 1);
#ifdef DI26_BENCHMARK_BOOST_SHARED
        const auto scope = boost_di::make_injector(boost_di::bind<Scoped>().in(boost_di::extension::shared));
        Report("scoped", [&] { return scope.create<std::shared_ptr<Scoped>>(); }, 1);
#endif
#else
        using di::ServiceLifetimeType;
        const auto provider = di::RegistrationList<>::Create()
                                  .Add<Singleton>()
                                  .Add<Transient, ServiceLifetimeType::Transient>()
                                  .Add<Scoped, ServiceLifetimeType::Scoped>()
                                  .Build()
                                  .BuildProvider();
        const auto scope = provider.CreateScope();
        const auto singleton = [&] { return provider.GetRequiredService<Singleton>(); };
        const auto transient = [&] { return provider.GetRequiredService<Transient>(); };
        Report("singleton", singleton, 1);
        Report("scoped", [&] { return scope.GetRequiredService<Scoped>(); }, 1);
#endif
        Report("transient_with_dependency", transient, 1);
        Report("singleton", singleton, 4);
        Report("transient_with_dependency", transient, 4);
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
