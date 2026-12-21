#include "util/TmpFile.hpp"

#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <utility>

namespace {

std::string
readFile(std::string const& path)
{
    std::ifstream ifs{path};
    return {std::istreambuf_iterator<char>{ifs}, std::istreambuf_iterator<char>{}};
}

}  // namespace

TEST(TmpFileTests, WritesContentAndRemovesFile)
{
    std::string path;
    {
        TmpFile const file{"content"};
        path = file.path;
        EXPECT_EQ(readFile(path), "content");
    }
    EXPECT_FALSE(std::filesystem::exists(path));
}

TEST(TmpFileTests, MoveConstruction)
{
    TmpFile original{"content"};
    auto const path = original.path;

    TmpFile const moved{std::move(original)};

    EXPECT_TRUE(original.path.empty());  // NOLINT(bugprone-use-after-move)
    EXPECT_EQ(moved.path, path);
    EXPECT_EQ(readFile(path), "content");
}

TEST(TmpFileTests, MoveAssignment)
{
    TmpFile source{"source"};
    TmpFile target{"target"};
    auto const sourcePath = source.path;
    auto const targetPath = target.path;

    target = std::move(source);

    EXPECT_TRUE(source.path.empty());  // NOLINT(bugprone-use-after-move)
    EXPECT_EQ(target.path, sourcePath);
    EXPECT_EQ(readFile(sourcePath), "source");
    EXPECT_FALSE(std::filesystem::exists(targetPath));
}

TEST(TmpFileTests, SelfMoveAssignment)
{
    TmpFile file{"content"};
    auto const path = file.path;

    [&](TmpFile& from) { file = std::move(from); }(file);  // avoids the compiler catching self-move

    EXPECT_EQ(file.path, path);
    EXPECT_EQ(readFile(path), "content");
}
