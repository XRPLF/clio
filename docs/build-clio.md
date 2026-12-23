# How to build Clio

`Clio` is built with [CMake](https://cmake.org/) and uses [Conan](https://conan.io/) for managing dependencies.
`Clio` is written in C++23 and therefore requires a modern compiler.

## Minimum Requirements

- [Python 3.7](https://www.python.org/downloads/)
- [Conan 2.20.1](https://conan.io/downloads.html)
- [CMake 4.0](https://cmake.org/download/)
- [**Optional**] [GCovr](https://gcc.gnu.org/onlinedocs/gcc/Gcov.html): needed for code coverage generation
- [**Optional**] [CCache](https://ccache.dev/): speeds up compilation if you are going to compile Clio often

We use the Nix-based Docker image `ghcr.io/xrplf/xrpld/nix-ubuntu` to build `Clio`, see [Building Clio with Docker](#building-clio-with-docker).
This image is produced by [xrpld](https://github.com/XRPLF/xrpld) and ships the compilers and tools listed below.

The same environment is available locally as a [Nix](https://nixos.org/) dev shell, reused from `xrpld` through [`flake.nix`](../flake.nix):

```sh
nix develop          # Clang on macOS, GCC on Linux
nix develop .#clang  # or .#gcc, .#apple-clang
```

The shell uses its own Conan home, `~/.conan2-nix`, and sets it up on entry.
With [direnv](https://direnv.net/), run `direnv allow` once to enter the shell automatically, using the provided `.envrc`.
See [xrpld's Nix guide](https://github.com/XRPLF/xrpld/blob/develop/docs/build/nix.md) for more details.

The following compiler version are guaranteed to work.
Any compiler with lower version may not be able to build Clio:

| Compiler    | Version |
| ----------- | ------- |
| GCC         | 15.2    |
| Clang       | 19      |
| Apple Clang | 17      |

### Conan Configuration

By default, Conan uses `~/.conan2` as it's home folder.
You can change it by using `$CONAN_HOME` env variable.
[More info about Conan home](https://docs.conan.io/2/reference/environment.html#conan-home).

> [!TIP]
> To setup Conan automatically, you can run `conan/init.sh`.
> This will set up the global configuration and profiles, and add the `xrplf` remote. It never deletes the Conan home directory.

The instruction below assumes that `$CONAN_HOME` is not set.

#### Profiles

The default profile is the file in `~/.conan2/profiles/default`.

Here are some examples of possible profiles:

**Mac apple-clang 17 example**:

```text
[settings]
arch={{detect_api.detect_arch()}}
build_type=Release
compiler=apple-clang
compiler.cppstd=20
compiler.libcxx=libc++
compiler.version=17
os=Macos

[conf]
grpc/1.50.1:tools.build:cxxflags+=["-Wno-missing-template-arg-list-after-template-kw"]
```

**Linux gcc-12 example**:

```text
[settings]
arch={{detect_api.detect_arch()}}
build_type=Release
compiler=gcc
compiler.cppstd=20
compiler.libcxx=libstdc++11
compiler.version=12
os=Linux

[conf]
tools.build:compiler_executables={"c": "/usr/bin/gcc-12", "cpp": "/usr/bin/g++-12"}
```

> [!NOTE]
> Although Clio is built using C++23, it's required to set `compiler.cppstd=20` in your profile for the time being as some of Clio's dependencies are not yet capable of building under C++23.

#### global.conf file

To increase the speed of downloading and uploading packages, add the following to the `~/.conan2/global.conf` file:

```text
core.download:parallel={{os.cpu_count()}}
core.upload:parallel={{os.cpu_count()}}
```

#### Artifactory

Make sure artifactory is setup with Conan.

```sh
conan remote add --index 0 xrplf https://conan.xrplf.org/repository/conan/
```

Now you should be able to download the prebuilt dependencies (including `xrpl` package) on supported platforms.

#### Conan lockfile

To achieve reproducible dependencies, we use a [Conan lockfile](https://docs.conan.io/2/tutorial/versioning/lockfiles.html).

The `conan.lock` file in the repository contains a "snapshot" of the current dependencies.
It is implicitly used when running `conan` commands, you don't need to specify it.

You have to update this file every time you add a new dependency or change a revision or version of an existing dependency.

To update a lockfile, run from the repository root: `./conan/lockfile/regenerate.sh`

## Building Clio

1. Navigate to Clio's root directory and run:

   ```sh
   mkdir build && cd build
   ```

2. Install dependencies through conan.

   ```sh
   conan install .. --output-folder . --build missing --settings build_type=Release
   ```

   > You can add `--profile:all <PROFILE_NAME>` to choose a specific conan profile.

3. Configure and generate build files with CMake.

   ```sh
   cmake -DCMAKE_TOOLCHAIN_FILE:FILEPATH=build/generators/conan_toolchain.cmake -DCMAKE_BUILD_TYPE=Release ..
   ```

   > You can add `-GNinja` to use the Ninja build system (instead of Make).

4. Now, you can build all targets or specific ones:

   ```sh
   # builds all targets
   cmake --build . --parallel 8
   # builds only clio_server target
   cmake --build . --parallel 8 --target clio_server
   ```

   You should see `clio_server` and `clio_tests` in the current directory.

> [!NOTE]
> If you've built Clio before and the build is now failing, it's likely due to updated dependencies. Try deleting the build folder and then rerunning the Conan and CMake commands mentioned above.

### CMake options

#### What to build

| Option              | Default | Target                   | Description                       |
| ------------------- | ------- | ------------------------ | --------------------------------- |
| `tests`             | OFF     | `clio_tests`             | Build the unit tests.             |
| `integration_tests` | OFF     | `clio_integration_tests` | Build the integration tests.      |
| `benchmark`         | OFF     | `clio_benchmark`         | Build the benchmarks.             |
| `snapshot`          | OFF     | `build_clio_snapshot`    | Build the snapshot tool.          |
| `docs`              | OFF     | `docs`                   | Add the API docs target.          |
| `docs_only`         | OFF     | `docs`                   | Configure only the `docs` target. |
| `package`           | OFF     | `package`                | Build the Debian package.         |

#### Compiling and linking

| Option     | Default | Description                             |
| ---------- | ------- | --------------------------------------- |
| `verbose`  | OFF     | Print the compiler and linker commands. |
| `pch`      | ON      | Precompile the most included headers.   |
| `use_mold` | ON      | Use `mold` if available (Linux).        |
| `use_lld`  | ON      | Use `lld` if available (Linux, Clang).  |

Only the `Debug` and `Release` build types are supported, and `CMAKE_BUILD_TYPE` defaults to `Release`.

On Linux, the first available enabled linker is used.
`CMAKE_LINKER_TYPE` overrides the choice on any platform.

With Clang, `pch` puts `-include-pch` into `compile_commands.json`, which only a clangd or clang-tidy of the same version as the compiler can read.
Otherwise, use `-Dpch=OFF`.
`lint` turns `pch` off.

#### Instrumentation and analysis

| Option                | Default        | Description                                                                                |
| --------------------- | -------------- | ------------------------------------------------------------------------------------------ |
| `coverage`            | OFF            | Instrument the build and add the `coverage_report` target.                                 |
| `coverage_format`     | `html-details` | Format of the coverage report: `html-details`, `html`, `xml`, `json`, `lcov` or `txt`.     |
| `coverage_extra_args` |                | Extra `gcovr` arguments.                                                                   |
| `lint`                | OFF            | Run `clang-tidy` while compiling, see [clang-tidy](#using-clang-tidy-for-static-analysis). |
| `time_trace`          | OFF            | Write `-ftime-trace` compiler trace reports (Clang).                                       |

#### Shared CMake modules

The modules in [`cmake/shared`](../cmake/shared) are shared with [xrpld](https://github.com/XRPLF/xrpld/tree/develop/cmake/shared).
Keep them identical to xrpld's copies: change them in xrpld first, then copy them here.

### Building with sanitizers

To build Clio with `AddressSanitizer`, `ThreadSanitizer` or `UndefinedBehaviorSanitizer`, follow [xrpld's sanitizer guide](https://github.com/XRPLF/xrpld/blob/develop/docs/build/sanitizers.md). Clio's runtime options and suppressions are in [`sanitizers/suppressions`](../sanitizers/suppressions), and every executable has them compiled in.

### Generating API docs for Clio

The API documentation for Clio is generated by [Doxygen](https://www.doxygen.nl/index.html). If you want to generate the API documentation when building Clio, make sure to install Doxygen 1.14.0 on your system.

To generate the API docs, please use CMake option `-Ddocs=ON` as described above and build the `docs` target.
To build only the docs, without installing the dependencies through conan, configure with `-Ddocs_only=ON` instead.

To view the generated files, go to `build/docs/html`.
Open the `index.html` file in your browser to see the documentation pages.

![API index page](./img/doxygen-docs-output.png "API index page")

## Building Clio with Docker

It is also possible to build Clio using [Docker](https://www.docker.com/) if you don't want to install all the dependencies on your machine.

```sh
docker run -it ghcr.io/xrplf/xrpld/nix-ubuntu:sha-d10aba2
git clone https://github.com/XRPLF/clio
cd clio
```

Follow the same steps in the [Building Clio](#building-clio) section. You can use `--profile:all gcc` or `--profile:all clang` with the `conan install` command to choose the desired compiler.

## Developing against `xrpld` in standalone mode

If you wish to develop against an `xrpld` instance running in standalone mode there are a few quirks of both Clio and `xrpld` that you need to keep in mind. You must:

1. Advance the `xrpld` ledger to at least ledger 256.
2. Wait 10 minutes before first starting Clio against this standalone node.

## Building with a Custom `libxrpl`

Sometimes, during development, you need to build against a custom version of `libxrpl`. (For example, you may be developing compatibility for a proposed amendment that is not yet merged to the main `xrpld` codebase.) To build Clio with compatibility for a custom fork or branch of `xrpld`, follow these steps:

1. First, pull/clone the appropriate `xrpld` version and switch to the branch you want to build.
   The following example uses a `2.5.0-rc1` tag of xrpld in the main branch:

   ```sh
   git clone https://github.com/XRPLF/xrpld/
   cd xrpld
   git checkout 2.5.0-rc1
   ```

2. Export a custom package to your local Conan store using a user/channel:

   ```sh
   conan export . --user=my --channel=feature
   ```

3. Patch your local Clio build to use the right package.

   Edit `conanfile.py` in the Clio repository root. Replace the `xrpl` requirement with the custom package version from the previous step. This must also include the current version number from your `xrpld` branch. For example:

   ```py
   # ... (excerpt from conanfile.py)
   requires = [
       'boost/1.83.0',
       'cassandra-cpp-driver/2.17.0',
       'fmt/10.1.1',
       'protobuf/3.21.9',
       'grpc/1.50.1',
       'openssl/1.1.1v',
       'xrpl/2.5.0-rc1@my/feature', # Use your exported version here
       'zlib/1.3.1',
       'libbacktrace/cci.20210118'
   ]
   ```

4. Build Clio as you would have before.

   See [Building Clio](#building-clio) for details.

## Using `clang-tidy` for static analysis

Clang-tidy can be run by CMake when building the project.
To achieve this, you just need to provide the option `-Dlint=ON` when generating CMake files:

```sh
cmake -DCMAKE_TOOLCHAIN_FILE:FILEPATH=build/generators/conan_toolchain.cmake -DCMAKE_BUILD_TYPE=Release -Dlint=ON ..
```

By default CMake will try to find `clang-tidy` automatically in your system.
To force CMake to use your desired binary, set the `CLIO_CLANG_TIDY_BIN` environment variable to the path of the `clang-tidy` binary. For example:

```sh
export CLIO_CLANG_TIDY_BIN=/opt/homebrew/opt/llvm/bin/clang-tidy
```
