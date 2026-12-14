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

namespace di {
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

    class ServiceCollection {
    public:

        template <template <class> concept Requirement, class... Impls>
        const std::vector<ServiceVariant<Impls...>>& GetSingletons() const {
            using Services = std::vector<ServiceVariant<Impls...>>;
            const auto id = GetRequirementId<Requirement, Impls...>();
            return std::any_cast<const Services&>(collection_.at(id));
        }

        template <template <class> concept Requirement, class... Impls>
        const std::vector<ServiceVariant<Impls...>>* FindSingletons() const {
            using Services = std::vector<ServiceVariant<Impls...>>;
            const auto id = GetRequirementId<Requirement, Impls...>();
            const auto entry = collection_.find(id);
            if (entry == collection_.end()) {
                return nullptr;
            }

            return std::any_cast<Services>(&entry->second);
        }

        template <template <class> concept Requirement, class... Impls, class... Args>
            requires(sizeof...(Impls) > 0) && (Requirement<Impls> && ...) &&
                    (std::constructible_from<Impls, Args...> && ...) &&
                    (sizeof...(Impls) == 1 || sizeof...(Args) == 0)
        ServiceCollection& AddSingleton(Args&&... args) {
            using Services = std::vector<ServiceVariant<Impls...>>;

            Services registrations{};

            registrations.reserve(sizeof...(Impls));

            [&]<std::size_t... Indices>(std::index_sequence<Indices...>) {
                (registrations.emplace_back(std::in_place_index<Indices>,
                                            std::make_shared<Impls>(std::forward<Args>(args)...)),
                 ...);
            }(std::index_sequence_for<Impls...>{});

            const auto id = GetRequirementId<Requirement, Impls...>();

            auto [entry, inserted] = collection_.try_emplace(id, std::move(registrations));

            if (!inserted) {
                auto& services = std::any_cast<Services&>(entry->second);
                services.append_range(std::views::as_rvalue(registrations));
            }

            return *this;
        };

    private:
        std::unordered_map<std::type_index, std::any> collection_;
    };
} // namespace di

#endif // DI26_SERVICECOLLECTION_HPP
