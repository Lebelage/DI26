#include <di26/di26.hpp>

#include <iostream>

struct AppConfig {
    int port = 8080;
};

int main() {
    const auto provider = di::RegistrationList<>::Create()
                              .Add<AppConfig>()
                              .Build()
                              .BuildProvider();

    const auto config = provider.GetRequiredService<AppConfig>();
    std::cout << "Application port: " << config->port << '\n';
}
