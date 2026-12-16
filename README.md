# DI26

Header-only C++26 dependency injection with compile-time graph validation and singleton, scoped, and transient lifetimes.

## Use in a CMake project

DI26 requires CMake 4.5 or later and a C++26 compiler with concept template parameter support.

```cmake
add_subdirectory(path/to/DI26)
target_link_libraries(app PRIVATE DI26::di26)
```

For an installed copy, use `find_package(DI26 CONFIG REQUIRED)` in place of `add_subdirectory` and link the same target.

## Examples

The [standalone CMake consumer](examples/consumer) registers and resolves an `AppConfig` service by type.

```cpp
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
```

Run the consumer against this checkout from the repository root in MSYS2 CLANG64.

```sh
cmake -S examples/consumer -B cmake-build-clang64/consumer -G Ninja \
  -DCMAKE_CXX_COMPILER=clang++ -DDI26_SOURCE_DIR="$(pwd -W)"
cmake --build cmake-build-clang64/consumer
./cmake-build-clang64/consumer/di26_consumer.exe
```

To try `find_package` after the standalone build below, install DI26 and configure the consumer in a fresh build directory.

```sh
cmake --install cmake-build-clang64 --prefix "$(pwd -W)/cmake-build-clang64/install"
cmake -S examples/consumer -B cmake-build-clang64/consumer-installed -G Ninja \
  -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_PREFIX_PATH="$(pwd -W)/cmake-build-clang64/install"
cmake --build cmake-build-clang64/consumer-installed
./cmake-build-clang64/consumer-installed/di26_consumer.exe
```

- The [worker example](examples/worker.cpp) injects a logger registered by concept and configuration registered by type into a transient worker. Run `cmake-build-clang64/di26_example.exe` after the standalone build below.
- The [scoped example](examples/scoped.cpp) keeps request state local to each scope. Run `cmake-build-clang64/di26_scoped_example.exe` after the standalone build below.

## Service resolution

`BuildProvider()` checks the full registration graph for missing dependencies, cycles, incompatible constructors or factories, and singleton-to-scoped dependencies. Resolution uses the last registration for a key. `AddFactory` takes an optional list of dependency keys, and its resolver is valid for the duration of the factory call.

## Scoped ownership

- `CreateScope()` starts a fresh scoped cache. Copies of a scope share its cache, and all scopes from the same root share the singleton cache.
- The cache owns each scoped instance through a `std::shared_ptr`. The last copy of the scope releases the cache's references. A caller that retains a `shared_ptr` keeps the service alive until its last owner releases it. Use `std::weak_ptr` for non-owning observation.
- A scope can outlive the original provider because it shares ownership of the root state. Resolving a scoped service directly from the root throws. Container synchronization protects construction and publication. The service implementation is responsible for thread-safe access to its own state.

## Build and test

```sh
cmake --preset clang64
cmake --build --preset clang64
ctest --test-dir cmake-build-clang64 --output-on-failure
cmake --install cmake-build-clang64 --prefix path/to/prefix
```

Optional release benchmarks compare DI26, Boost.DI, and .NET DI.
