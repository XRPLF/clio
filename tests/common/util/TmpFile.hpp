#pragma once

#include <fmt/format.h>

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <ios>
#include <iostream>
#include <random>
#include <string>
#include <string_view>
#include <utility>

struct TmpFile {
    std::string path;

    TmpFile(std::string_view content) : path{uniquePath().string()}
    {
        std::ofstream ofs;
        ofs.open(path, std::ios::out);
        ofs << content;
    }

    static TmpFile
    empty()
    {
        return TmpFile{""};
    }

    TmpFile(TmpFile const&) = delete;
    TmpFile(TmpFile&& other) : path{std::move(other.path)}
    {
        other.path.clear();
    }
    TmpFile&
    operator=(TmpFile const&) = delete;
    TmpFile&
    operator=(TmpFile&& other)
    {
        if (this != &other) {
            if (not path.empty())
                std::filesystem::remove(path);
            path = std::move(other.path);
            other.path.clear();
        }
        return *this;
    }

    ~TmpFile()
    {
        if (not path.empty())
            std::filesystem::remove(path);
    }

private:
    // Not std::tmpnam, which makes the GNU linker warn, and linker warnings are errors in CI.
    static std::filesystem::path
    uniquePath()
    {
        std::random_device device;
        auto const name =
            fmt::format("clio_{:016x}", std::uniform_int_distribution<std::uint64_t>{}(device));
        return std::filesystem::temp_directory_path() / name;
    }
};
