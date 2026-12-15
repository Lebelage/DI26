#ifndef DI26_TYPEDSERVICEPROVIDER_HPP
#define DI26_TYPEDSERVICEPROVIDER_HPP

#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

#include "ServiceCollection.hpp"

namespace di26 {
    enum class ServiceLifetime { Singleton, Transient, Scoped };

    template <template <class> concept Requirement, class Impl,
              ServiceLifetime Lifetime = ServiceLifetime::Singleton>
        requires Requirement<Impl>
    struct Registration {
        using RequirementKey = di::RequirementKey<Requirement>;
        using Implementation = Impl;
        static constexpr auto lifetime = Lifetime;
    };

    template <class... Registrations>
    class TypedServiceProvider {
        template <class Registration>
        struct ServiceSlot {
            using Implementation = Registration::Implementation;

            std::shared_ptr<Implementation> GetOrCreate() {
                std::call_once(initialized, [this] { instance = std::make_shared<Implementation>(); });
                return instance;
            }

            std::once_flag initialized;
            std::shared_ptr<Implementation> instance;
        };

        using Slots = std::tuple<ServiceSlot<Registrations>...>;

        template <std::size_t Index>
        using RegistrationAt = std::tuple_element_t<Index, std::tuple<Registrations...>>;

    public:
        TypedServiceProvider() : singletons_(std::make_shared<Slots>()) {}

        TypedServiceProvider CreateScope() const {
            return TypedServiceProvider(singletons_);
        }

        template <template <class> concept Requirement>
        auto GetServices() const {
            constexpr auto indices = MatchingIndices<Requirement>();
            if constexpr (indices.empty()) {
                return std::array<std::monostate, 0>{};
            } else {
                return CollectServices<indices>(std::make_index_sequence<indices.size()>{});
            }
        }

        template <template <class> concept Requirement>
        auto GetRequiredService() const {
            constexpr auto indices = MatchingIndices<Requirement>();
            if constexpr (indices.empty()) {
                throw std::out_of_range("Required service is not registered");
            } else {
                return Resolve<indices.back()>();
            }
        }

    private:
        explicit TypedServiceProvider(std::shared_ptr<Slots> singletons)
            : singletons_(std::move(singletons)), scoped_(std::make_shared<Slots>()) {}

        template <template <class> concept Requirement>
        static consteval auto MatchingIndices() {
            constexpr std::array<bool, sizeof...(Registrations)> matches{
                std::same_as<di::RequirementKey<Requirement>, typename Registrations::RequirementKey>...};
            std::array<std::size_t, std::ranges::count(matches, true)> indices{};
            std::size_t next = 0;
            for (std::size_t index = 0; index < matches.size(); ++index) {
                if (matches[index]) {
                    indices[next++] = index;
                }
            }
            return indices;
        }

        template <auto Indices, std::size_t... Positions>
        auto CollectServices(std::index_sequence<Positions...>) const {
            using Service =
                di::ServiceVariant<typename RegistrationAt<Indices[Positions]>::Implementation...>;
            std::vector<Service> services;
            services.reserve(sizeof...(Positions));
            (services.emplace_back(std::in_place_index<Positions>, Resolve<Indices[Positions]>()), ...);
            return services;
        }

        template <std::size_t Index>
        auto Resolve() const {
            using Service = RegistrationAt<Index>;
            if constexpr (Service::lifetime == ServiceLifetime::Transient) {
                return std::make_shared<typename Service::Implementation>();
            } else if constexpr (Service::lifetime == ServiceLifetime::Scoped) {
                if (!scoped_) {
                    throw std::logic_error("Scoped service requires a scope");
                }
                return std::get<Index>(*scoped_).GetOrCreate();
            } else {
                return std::get<Index>(*singletons_).GetOrCreate();
            }
        }

        std::shared_ptr<Slots> singletons_;
        std::shared_ptr<Slots> scoped_;
    };

    template <class... Registrations>
    auto BuildProvider(const std::tuple<Registrations...>&) {
        return TypedServiceProvider<Registrations...>{};
    }
} // namespace di26

#endif // DI26_TYPEDSERVICEPROVIDER_HPP
