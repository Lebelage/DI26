#ifndef DI26_DETAIL_SERVICEGRAPH_HPP
#define DI26_DETAIL_SERVICEGRAPH_HPP

#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <span>
#include <tuple>

#include "Registration.hpp"

namespace di::detail {
    template <class... Registrations>
    class ServiceGraph {
    public:
        static constexpr std::size_t RegistrationCount = sizeof...(Registrations);

        template <std::size_t Index>
        using RegistrationAt = std::tuple_element_t<Index, std::tuple<Registrations...>>;

        template <class Key>
        static consteval auto MatchingIndices() {
            constexpr std::array<bool, RegistrationCount> matches{
                std::same_as<Key, typename Registrations::ServiceKey>...};

            std::array<std::size_t, std::ranges::count(matches, true)> indices{};
            std::size_t next = 0;
            for (std::size_t index = 0; index < matches.size(); ++index) {
                if (matches[index]) {
                    indices[next++] = index;
                }
            }
            return indices;
        }

        template <class Key>
        static consteval std::size_t LastRegistrationIndex() {
            constexpr auto indices = MatchingIndices<Key>();
            return indices.empty() ? RegistrationCount : indices.back();
        }

        template <class Resolver>
        static consteval void Validate() {
            constexpr auto error = CheckGraph();
            static_assert(error != GraphError::MissingRegistration, "Required service is not registered");
            static_assert(error != GraphError::Cycle, "Circular service dependency");
            static_assert(error != GraphError::ScopedDependencyInSingleton,
                          "Singleton service depends on a scoped service");
            if constexpr (error == GraphError::None) {
                (ValidateFactory<Resolver, Registrations>(), ...);
            }
        }

    private:
        template <class... Keys>
        static consteval auto DependencyIndices(ConstructorDependenciesByKey<Keys...>) {
            return std::array<std::size_t, sizeof...(Keys)>{LastRegistrationIndex<Keys>()...};
        }

        template <class Service>
        static constexpr auto dependencyIndices = DependencyIndices(typename Service::Dependencies{});

        enum class GraphError { None, MissingRegistration, Cycle, ScopedDependencyInSingleton };
        enum class VisitState { Unvisited, Visiting, Complete };

        static consteval GraphError CheckGraph() {
            const std::array<std::span<const std::size_t>, RegistrationCount> dependencies{
                std::span<const std::size_t>{dependencyIndices<Registrations>}...};
            const std::array<ServiceLifetimeType, RegistrationCount> lifetimes{Registrations::lifetime...};
            std::array<VisitState, RegistrationCount> states{};
            std::array<bool, RegistrationCount> requiresScope{};

            const auto visit = [&](this const auto& self, std::size_t index) -> GraphError {
                if (states[index] == VisitState::Visiting) {
                    return GraphError::Cycle;
                }
                if (states[index] == VisitState::Complete) {
                    return GraphError::None;
                }

                states[index] = VisitState::Visiting;
                requiresScope[index] = lifetimes[index] == ServiceLifetimeType::Scoped;
                for (const auto dependency : dependencies[index]) {
                    if (dependency == RegistrationCount) {
                        return GraphError::MissingRegistration;
                    }
                    if (const auto error = self(dependency); error != GraphError::None) {
                        return error;
                    }
                    requiresScope[index] = requiresScope[index] || requiresScope[dependency];
                }

                if (lifetimes[index] == ServiceLifetimeType::Singleton && requiresScope[index]) {
                    return GraphError::ScopedDependencyInSingleton;
                }
                states[index] = VisitState::Complete;
                return GraphError::None;
            };

            for (std::size_t index = 0; index < RegistrationCount; ++index) {
                if (const auto error = visit(index); error != GraphError::None) {
                    return error;
                }
            }
            return GraphError::None;
        }

        template <class Resolver, class Service>
        static consteval void ValidateFactory() {
            static_assert(requires(const Resolver& resolver) { Service::Create(resolver); },
                          "Service constructor or factory does not match the declared dependencies");
        }
    };
} // namespace di::detail

#endif // DI26_DETAIL_SERVICEGRAPH_HPP
