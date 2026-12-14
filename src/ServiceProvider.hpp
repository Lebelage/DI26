//
// Created by sonora on 14.12.2026.
//

#ifndef DI26_SERVICEPROVIDER_HPP
#define DI26_SERVICEPROVIDER_HPP

#include <memory>
#include <stdexcept>
#include <utility>
#include <vector>

#include "ServiceCollection.hpp"

namespace di26 {
    class ServiceProvider {
    public:
        explicit ServiceProvider(std::unique_ptr<di::ServiceCollection> collection)
            : collection_(std::move(collection)) {
            if (!collection_) {
                throw std::invalid_argument("ServiceProvider requires a service collection");
            }
        }

        template <template <class> concept Requirement, class... Impls>
        std::vector<di::ServiceVariant<Impls...>> GetServices() const {
            const auto* services = collection_->FindSingletons<Requirement, Impls...>();
            if (services == nullptr) {
                return {};
            }

            return *services;
        }

        template <template <class> concept Requirement, class... Impls>
        di::ServiceVariant<Impls...> GetRequiredService() const {
            const auto* services = collection_->FindSingletons<Requirement, Impls...>();
            if (services == nullptr || services->empty()) {
                throw std::out_of_range("Required service is not registered");
            }

            return services->back();
        }

    private:
        std::unique_ptr<di::ServiceCollection> collection_;
    };
}

#endif // DI26_SERVICEPROVIDER_HPP
