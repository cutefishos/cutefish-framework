// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#include <gtest/gtest.h>

#include "cutefish/files/local_file_system.h"
#include "../posix_p.h"
#include "testing.h"

namespace cutefish::files {

TEST(CopyConflictTest, SkippingAnExistingFileTransfersNoBytes)
{
    testing::TemporaryDirectory dir;
    const auto source = dir.filePath("source");
    const auto destination = dir.filePath("destination");
    testing::writeFile(source, "new");
    testing::writeFile(destination, "original");

    OperationContext ctx;
    int questions = 0;
    ctx.conflict = [&](const std::string& from, const std::string& to) {
        EXPECT_EQ(source, from);
        EXPECT_EQ(destination, to);
        EXPECT_EQ(0u, ctx.bytes);
        ++questions;
        return ConflictPolicy::Skip;
    };

    EXPECT_TRUE(LocalFileSystem::copy(source, destination, ConflictPolicy::Ask, ctx).empty());
    EXPECT_EQ(1, questions);
    EXPECT_EQ(0u, ctx.bytes);
    EXPECT_EQ("original", testing::readFile(destination));
}

TEST(CopyConflictTest, AFileAppearingDuringCopyStillRequiresConfirmation)
{
    testing::TemporaryDirectory dir;
    const auto source = dir.filePath("source");
    const auto destination = dir.filePath("destination");
    testing::writeFile(source, "new");

    OperationContext ctx;
    ctx.progress = [&](uint64_t, uint64_t) { testing::writeFile(destination, "concurrent"); };
    ctx.conflict = [](const std::string&, const std::string&) { return ConflictPolicy::KeepBoth; };

    EXPECT_EQ(dir.filePath("destination (1)"), LocalFileSystem::copy(source, destination, ConflictPolicy::Ask, ctx));
    EXPECT_EQ("concurrent", testing::readFile(destination));
    EXPECT_EQ("new", testing::readFile(dir.filePath("destination (1)")));
}

TEST(CopyConflictTest, MtpUsesTheFinalNameFromTheFirstWrite)
{
    testing::TemporaryDirectory dir;
    const auto source = dir.filePath("video");
    const auto destination = dir.filePath("copy");
    testing::writeFile(source, "contents");
    testing::writeFile(destination, "existing");

    OperationContext ctx;
    const auto kept = dir.filePath("copy (1)");
    ctx.progress = [&](uint64_t, uint64_t) {
        EXPECT_TRUE(testing::exists(kept));
        EXPECT_EQ(3u, testing::entries(dir.path()).size());
    };
    EXPECT_EQ(kept, internal::copyInto(internal::Parent(source), internal::Parent(destination), source,
                                       destination, ConflictPolicy::KeepBoth, ctx, true));
    EXPECT_EQ("existing", testing::readFile(destination));
    EXPECT_EQ("contents", testing::readFile(kept));
}

TEST(CopyConflictTest, CancelingAnMtpCopyRemovesOnlyTheNewFile)
{
    testing::TemporaryDirectory dir;
    const auto source = dir.filePath("video");
    const auto destination = dir.filePath("copy");
    testing::writeFile(source, "contents");
    OperationContext ctx;
    ctx.progress = [&](uint64_t, uint64_t) { ctx.canceled = true; };
    EXPECT_EQ(ECANCELED, testing::errorCode([&] {
        internal::copyInto(internal::Parent(source), internal::Parent(destination), source, destination,
                           ConflictPolicy::Fail, ctx, true);
    }));
    EXPECT_FALSE(testing::exists(destination));
    EXPECT_EQ("contents", testing::readFile(source));
}

} // namespace cutefish::files
