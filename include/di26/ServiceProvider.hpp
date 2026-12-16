//
// Created by sonora on 14.12.2026.
//

#ifndef DI26_SERVICEPROVIDER_HPP
#define DI26_SERVICEPROVIDER_HPP

#include <array>
#include <atomic>
#include <cstddef>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

#include "detail/ServiceGraph.hpp"

namespace di::detail {
    template <class Impl>
    class ServiceSlot {
    public:
        template <class Factory>
        std::shared_ptr<Impl> GetOrCreate(std::recursive_mutex& mutex, Factory factory) {
            if (!initialized_.load(std::memory_order_acquire)) {
                const std::lock_guard lock(mutex);
                if (!initialized_.load(std::memory_order_relaxed)) {
                    instance_ = factory();
                    // Readers copy the immutable slot without the mutex after publication.
                    initialized_.store(true, std::memory_order_release);
                }
            }
            return instance_;
        }

    private:
        std::shared_ptr<Impl> instance_;
        std::atomic<bool> initialized_{false};
    };
} // namespace di::detail

namespace di {
    template <class... Registrations>
    class ServiceProvider {
        using Graph = detail::ServiceGraph<Registrations...>;
        using Slots = std::tuple<detail::ServiceSlot<typename Registrations::Implementation>...>;

        template <std::size_t Index>
        using RegistrationAt = typename Graph::template RegistrationAt<Index>;

        struct RootState {
            Slots singletons;
            std::recursive_mutex mutex;
        };

        class ResolutionGuard {
        public:
            ResolutionGuard(const RootState& root, std::size_t index)
                : root_(&root), index_(index), previous_(current_) {
                for (auto* active = previous_; active != nullptr; active = active->previous_) {
                    if (active->root_ == root_ && active->index_ == index_) {
                        throw std::logic_error("Circular service dependency");
                    }
                }
                current_ = this;
            }

            ~ResolutionGuard() { current_ = previous_; }

            ResolutionGuard(const ResolutionGuard&) = delete;
            ResolutionGuard& operator=(const ResolutionGuard&) = delete;

        private:
            static inline thread_local const ResolutionGuard* current_ = nullptr;
            const RootState* root_;
            std::size_t index_;
            const ResolutionGuard* previous_;
        };

    public:
        ServiceProvider() : root_(std::make_shared<RootState>()) {
            Graph::template Validate<ServiceProvider>();
        }

        ServiceProvider CreateScope() const {
            return ServiceProvider(root_, std::make_shared<Slots>());
        }

        template <template <class> concept Requirement>
        auto GetServices() const {
            return GetServicesByKey<RequirementKey<Requirement>>();
        }

        template <class Service>
        auto GetServices() const {
            return GetServicesByKey<TypeKey<Service>>();
        }

        template <template <class> concept Requirement>
        auto GetRequiredService() const {
            return GetRequiredServiceByKey<RequirementKey<Requirement>>();
        }

        template <class Service>
        auto GetRequiredService() const {
            return GetRequiredServiceByKey<TypeKey<Service>>();
        }

    private:
        template <class... Keys>
        friend struct ConstructorDependenciesByKey;

        template <class Key>
        auto GetServicesByKey() const {
            constexpr auto indices = Graph::template MatchingIndices<Key>();
            if constexpr (indices.empty()) {
                return std::array<std::monostate, 0>{};
            } else {
                return CollectServices<indices>(std::make_index_sequence<indices.size()>{});
            }
        }

        template <class Key>
        auto GetRequiredServiceByKey() const {
            constexpr auto index = Graph::template LastRegistrationIndex<Key>();
            if constexpr (index == Graph::RegistrationCount) {
                static_assert(index != Graph::RegistrationCount, "Required service is not registered");
            } else {
                return Resolve<index>();
            }
        }

        explicit ServiceProvider(std::shared_ptr<RootState> root, std::shared_ptr<Slots> scoped = {})
            : root_(std::move(root)), scoped_(std::move(scoped)) {}

        template <auto Indices, std::size_t... Positions>
        auto CollectServices(std::index_sequence<Positions...>) const {
            if constexpr (((RegistrationAt<Indices[Positions]>::lifetime == ServiceLifetimeType::Scoped) ||
                           ...)) {
                RequireScope();
            }

            using Service =
                ServiceVariant<typename RegistrationAt<Indices[Positions]>::Implementation...>;
            std::vector<Service> services;
            services.reserve(sizeof...(Positions));
            (services.emplace_back(std::in_place_index<Positions>, Resolve<Indices[Positions]>()), ...);
            return services;
        }

        void RequireScope() const {
            if (!scoped_) {
                throw std::logic_error("Scoped service requires a scope");
            }
        }

        template <std::size_t Index>
        std::shared_ptr<typename RegistrationAt<Index>::Implementation> Resolve() const {
            using Service = RegistrationAt<Index>;
            if constexpr (Service::lifetime == ServiceLifetimeType::Transient) {
                return CreateInstance<Index>();
            } else if constexpr (Service::lifetime == ServiceLifetimeType::Scoped) {
                RequireScope();
                return std::get<Index>(*scoped_).GetOrCreate(root_->mutex, [this] {
                    return CreateInstance<Index>();
                });
            } else {
                return std::get<Index>(root_->singletons).GetOrCreate(root_->mutex, [this] {
                    return ServiceProvider(root_).template CreateInstance<Index>();
                });
            }
        }

        template <std::size_t Index>
        auto CreateInstance() const {
            const ResolutionGuard guard(*root_, Index);
            return RegistrationAt<Index>::Create(*this);
        }

        std::shared_ptr<RootState> root_;
        std::shared_ptr<Slots> scoped_;
    };
} // namespace di

#endif // DI26_SERVICEPROVIDER_HPP
