#include <di26/di26.hpp>

struct MissingService {};

int main() {
    const auto provider = di::RegistrationList<>::Create().Build().BuildProvider();
    (void)provider.GetRequiredService<MissingService>();
}
