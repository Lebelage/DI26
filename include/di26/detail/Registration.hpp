//
// Created by sonora on 12.12.2026.
//

#ifndef DI26_DETAIL_REGISTRATION_HPP
#define DI26_DETAIL_REGISTRATION_HPP

#include <concepts>
#include <memory>
#include <tuple>
#include <utility>
#include <variant>

namespace di {
    enum class ServiceLifetimeType { Singleton, Transient, Scoped };

    template <class... Impls>
    using ServiceVariant = std::variant<std::shared_ptr<Impls>...>;

    template <class T>
    struct TypeKey {};

    template <template <class> concept Requirement>
    struct RequirementKey {};

    template <class... Keys>
    struct ConstructorDependenciesByKey {
        template <class Impl, class Resolver>
            requires std::constructible_from<
                Impl,
                decltype(std::declval<const Resolver&>().template GetRequiredServiceByKey<Keys>())...>
        static std::shared_ptr<Impl> Create(const Resolver& resolver) {
            auto dependencies = std::tuple{resolver.template GetRequiredServiceByKey<Keys>()...};
            return std::apply(
                [](auto&&... args) { return std::make_shared<Impl>(std::forward<decltype(args)>(args)...); },
                std::move(dependencies));
        }
    };

    template <template <class> concept... Requirements>
    using ConstructorDependencies = ConstructorDependenciesByKey<RequirementKey<Requirements>...>;
} // namespace di

namespace di::factories {
    template <class Impl>
    struct DefaultFactory {
    private:
        static consteval auto GetDependencies() {
            if constexpr (requires { typename Impl::ConstructorDependencies; }) {
                return typename Impl::ConstructorDependencies{};
            } else {
                return ConstructorDependenciesByKey<>{};
            }
        }

    public:
        using Dependencies = decltype(GetDependencies());

        template <class Resolver>
            requires requires(const Resolver& resolver) { Dependencies::template Create<Impl>(resolver); }
        std::shared_ptr<Impl> operator()(const Resolver& resolver) const {
            return Dependencies::template Create<Impl>(resolver);
        }
    };

    template <class Resolver, class... Keys>
    class FactoryResolver {
    public:
        explicit FactoryResolver(const Resolver& resolver) : resolver_(resolver) {}

        template <class Service>
        auto GetRequiredService() const {
            ValidateDependency<TypeKey<Service>>();
            return resolver_.template GetRequiredService<Service>();
        }

        template <template <class> concept Requirement>
        auto GetRequiredService() const {
            ValidateDependency<RequirementKey<Requirement>>();
            return resolver_.template GetRequiredService<Requirement>();
        }

    private:
        template <class Key>
        static consteval void ValidateDependency() {
            static_assert((std::same_as<Key, Keys> || ...), "Factory dependency is not declared");
        }

        const Resolver& resolver_;
    };

    template <class Factory, class... Keys>
    struct DeclaredFactory {
        using Dependencies = ConstructorDependenciesByKey<Keys...>;

        template <class Resolver>
        decltype(auto) operator()(const Resolver& resolver) const {
            return Factory{}(FactoryResolver<Resolver, Keys...>{resolver});
        }
    };
} // namespace di::factories

namespace di {
    template <class Key, class Impl, ServiceLifetimeType Lifetime,
              class Factory = factories::DefaultFactory<Impl>>
    struct ServiceRegistration {
        using ServiceKey = Key;
        using Implementation = Impl;
        using Dependencies = typename Factory::Dependencies;
        static constexpr auto lifetime = Lifetime;

        template <class Resolver>
            requires requires(const Resolver& resolver) {
                { Factory{}(resolver) } -> std::convertible_to<std::shared_ptr<Impl>>;
            }
        static std::shared_ptr<Impl> Create(const Resolver& resolver) {
            return Factory{}(resolver);
        }
    };

    template <template <class> concept Requirement, class Impl,
              ServiceLifetimeType Lifetime = ServiceLifetimeType::Singleton,
              class Factory = factories::DefaultFactory<Impl>>
        requires Requirement<Impl>
    using Registration = ServiceRegistration<RequirementKey<Requirement>, Impl, Lifetime, Factory>;
} // namespace di

#endif // DI26_DETAIL_REGISTRATION_HPP
