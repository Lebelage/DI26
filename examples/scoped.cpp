#include <di26/di26.hpp>

#include <iostream>

struct RequestContext {
    int requestId = 0;
};

int main() {
    const auto provider = di::RegistrationList<>::Create()
                              .Add<RequestContext, di::ServiceLifetimeType::Scoped>()
                              .Build()
                              .BuildProvider();

    const auto firstRequest = provider.CreateScope();
    firstRequest.GetRequiredService<RequestContext>()->requestId = 42;

    const auto secondRequest = provider.CreateScope();
    std::cout << "First request ID: " << firstRequest.GetRequiredService<RequestContext>()->requestId << '\n';
    std::cout << "Second request ID: " << secondRequest.GetRequiredService<RequestContext>()->requestId << '\n';
}
