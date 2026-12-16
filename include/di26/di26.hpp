#ifndef DI26_DI26_HPP
#define DI26_DI26_HPP

#include <concepts>
#include <type_traits>

#include "ServiceProvider.hpp"
#include "detail/Registration.hpp"

namespace di {
    template <class... Registrations>
    class ServiceCollection {
    public:
        static constexpr ServiceCollection Create() {
            return ServiceCollection{};
        }

        ServiceProvider<Registrations...> BuildProvider() const {
            return ServiceProvider<Registrations...>{};
        }

    private:
        constexpr ServiceCollection() = default;
    };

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

        template <class Impl, ServiceLifetimeType Lifetime = ServiceLifetimeType::Singleton>
        static constexpr auto Add() {
            using Entry = ServiceRegistration<TypeKey<Impl>, Impl, Lifetime>;
            return RegistrationList<Entries..., Entry>{};
        }

        template <template <class> concept Requirement, class Impl,
                  ServiceLifetimeType Lifetime = ServiceLifetimeType::Singleton, class Factory, class... Keys>
            requires std::is_empty_v<Factory> && std::default_initializable<Factory>
        static constexpr auto AddFactory(Factory, ConstructorDependenciesByKey<Keys...> = {}) {
            using Entry = Registration<Requirement, Impl, Lifetime, factories::DeclaredFactory<Factory, Keys...>>;
            return RegistrationList<Entries..., Entry>{};
        }

        static constexpr auto Build() {
            return ServiceCollection<Entries...>::Create();
        }
    };
} // namespace di

#endif // DI26_DI26_HPP
