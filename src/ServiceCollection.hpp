//
// Created by sonora on 12.12.2026.
//

#ifndef DI26_SERVICECOLLECTION_HPP
#define DI26_SERVICECOLLECTION_HPP
#include <any>
#include <concepts>
#include <memory>
#include <ranges>
#include <typeindex>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>

#include "ServiceProvider.hpp"

namespace di {

    /// Lifetimes types
    enum class ServiceLifetimeType { Singleton, Transient, Scoped };

    /// Implementation variants type
    template <class... Impls>
    using ServiceVariant = std::variant<std::shared_ptr<Impls>...>;

    /// Collection concept key
    template <template <class> concept Requirement, class... Impls>
    struct RequirementKey {};

    /// Concept key getter
    template <template <class> concept Requirement, class... Impls>
    std::type_index GetRequirementId() {
        return std::type_index(typeid(RequirementKey<Requirement, Impls...>));
    };

    template <template <class> concept Requirement, class Impl,
              ServiceLifetimeType Lifetime = ServiceLifetimeType::Singleton>
        requires Requirement<Impl>
    struct Registration {
        using RequirementKey = di::RequirementKey<Requirement>;
        using Implementation = Impl;
        static constexpr auto lifetime = Lifetime;
    };

    template <class Registration>
    struct ServiceSlot {
        using Implementation = Registration::Implementation;

        std::shared_ptr<Implementation> GetOrCreate() {
            std::call_once(initialized, [this] { instance = std::make_shared<Implementation>(); });
        };

        std::once_flag initialized;
        std::shared_ptr<Implementation> instance;
    };

    template <class... Registrations>
    class ServiceCollection {
    public:
        static constexpr ServiceCollection Create() {
            return ServiceCollection{};
        }

    private:
        constexpr ServiceCollection() = default;

    public:
    public:

        template <template <class> concept Requirement>
        static consteval auto MatchingIndices() {
            constexpr std::array<bool, sizeof...(Registrations)> matches = {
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

    private:
        friend class ServiceProvider;

        using Slots = std::tuple<ServiceSlot<Registrations>...>;

        template <std::size_t Index>
        using RegistrationAt = std::tuple_element_t<Index, std::tuple<Registrations...>>;
    };

    /// Registration list to pipeline registration
    template <class... Entries>
    struct RegistrationList {
        static constexpr auto Create() {
            return RegistrationList<>{};
        }

        template <template <class> concept Requirement, class Impl,
                  ServiceLifetimeType Lifetime = ServiceLifetimeType::Singleton>
        static constexpr auto Add() {
            using Entry = Registration<Requirement, Impl, Lifetime>;
            return RegistrationList<Entries..., Entry>{};
        }

        static constexpr auto Build() {
            return ServiceCollection<Entries...>::Create();
        }
    };

} // namespace di

#endif // DI26_SERVICECOLLECTION_HPP
