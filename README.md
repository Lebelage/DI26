# DI26

Header-only C++26 dependency injection with compile-time graph validation and singleton, scoped, and transient lifetimes.

## Requirements

- The build commands below use Ninja and [CMake 4.5 or later](https://cmake.org/download/).
- A C++26 compiler that can use a concept as a template argument (`template <template <class> concept Requirement>`). Check your compiler by building the `di26_example` target, which uses this feature. [P2841R7](https://wg21.link/P2841R7) · [Clang feature status](https://clang.llvm.org/cxx_status.html)
- The C++ standard library and system thread support. DI26 is header-only and has no third-party library dependencies.

### Windows (x64)

Install [MSYS2](https://www.msys2.org/), open **MSYS2 CLANG64**, and update it with `pacman -Syu`. If the update asks you to restart the shell, reopen CLANG64 and run the update again.

```sh
pacman -S --needed mingw-w64-clang-x86_64-clang mingw-w64-clang-x86_64-cmake mingw-w64-clang-x86_64-ninja
cmake --preset clang64
cmake --build --preset clang64
ctest --test-dir cmake-build-clang64 --output-on-failure
```

Verified with MSYS2 Clang 23.1.7 and CMake 4.5.1. In CLion, select the CLANG64 compiler from `C:\msys64\clang64\bin\clang++.exe` with the default MSYS2 install path. [MSYS2 CLANG64 environment](https://www.msys2.org/docs/environments/#clang64)

### macOS

Install the macOS SDK and Command Line Tools with `xcode-select --install` if Xcode or the Command Line Tools are missing. Install LLVM, CMake, and Ninja with Homebrew. [Apple Command Line Tools](https://developer.apple.com/documentation/xcode/installing-the-command-line-tools) · [Homebrew LLVM](https://formulae.brew.sh/formula/llvm)

```sh
brew install llvm cmake ninja
cmake --preset macos-clang
cmake --build --preset macos-clang
ctest --test-dir cmake-build-macos-clang --output-on-failure
```

The preset selects LLVM from the default Homebrew paths for Apple Silicon and Intel. If you have a compatible compiler in a different location, pass `-DCMAKE_CXX_COMPILER=/path/to/clang++` when configuring a fresh build directory. Check compiler compatibility with the example build.

### Linux

Install a compatible C++26 compiler, the C++ standard library development files, CMake 4.5 or later, and Ninja. On Debian or Ubuntu, `build-essential` provides the system development toolchain and `ninja-build` provides Ninja. Use the Kitware distribution if your distribution ships an older CMake. [Kitware downloads](https://cmake.org/download/)

The commands below use `clang++-23` from [LLVM's Debian and Ubuntu packages](https://apt.llvm.org/). Set `CMAKE_CXX_COMPILER` to the executable you installed and check compiler compatibility with the example build.

```sh
cmake -S . -B cmake-build-linux -G Ninja -DCMAKE_CXX_COMPILER=clang++-23
cmake --build cmake-build-linux
ctest --test-dir cmake-build-linux --output-on-failure
```

### Optional benchmarks

- The DI26 C++ benchmark uses the same toolchain as the library.
- The Boost.DI benchmark requires the [Boost.DI headers](https://github.com/boost-ext/di). Set `DI26_BOOST_DI_INCLUDE_DIR` to the directory containing `boost/di.hpp` if CMake needs its location.
- The .NET DI benchmark requires the [.NET 10 SDK](https://dotnet.microsoft.com/download/dotnet/10.0).

## Use in a CMake project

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

To try `find_package` after the standalone Windows build, install DI26 and configure the consumer in a fresh build directory.

```sh
cmake --install cmake-build-clang64 --prefix "$(pwd -W)/cmake-build-clang64/install"
cmake -S examples/consumer -B cmake-build-clang64/consumer-installed -G Ninja \
  -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_PREFIX_PATH="$(pwd -W)/cmake-build-clang64/install"
cmake --build cmake-build-clang64/consumer-installed
./cmake-build-clang64/consumer-installed/di26_consumer.exe
```

- The [worker example](examples/worker.cpp) injects a logger registered by concept and configuration registered by type into a transient worker. Run the `di26_example` executable from your build directory.
- The [scoped example](examples/scoped.cpp) keeps request state local to each scope. Run the `di26_scoped_example` executable from your build directory.

## Service resolution

`BuildProvider()` checks the full registration graph for missing dependencies, cycles, incompatible constructors or factories, and singleton-to-scoped dependencies. Resolution uses the last registration for a key. `AddFactory` takes an optional list of dependency keys, and its resolver is valid for the duration of the factory call.

## Scoped ownership

- `CreateScope()` starts a fresh scoped cache. Copies of a scope share its cache, and all scopes from the same root share the singleton cache.
- The cache owns each scoped instance through a `std::shared_ptr`. The last copy of the scope releases the cache's references. A caller that retains a `shared_ptr` keeps the service alive until its last owner releases it. Use `std::weak_ptr` for non-owning observation.
- A scope can outlive the original provider because it shares ownership of the root state. Resolving a scoped service directly from the root throws. Container synchronization protects construction and publication. The service implementation is responsible for thread-safe access to its own state.
