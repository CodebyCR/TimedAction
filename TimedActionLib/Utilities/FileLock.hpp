//
// Created by Christoph Rohde on 01.01.27.
//

#pragma once

#include <cerrno>
#include <filesystem>
#include <utility>

#if defined(_WIN32)
#include <fcntl.h>
#include <io.h>
#include <share.h>
#include <sys/stat.h>
#else
#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>
#endif

namespace TimedAction {

/// ### FileLock
/// Notices whether another process on the same computer uses the same files.
///
/// The system releases the lock when the process ends, also after a crash.
/// The file itself remains, otherwise two processes could lock different files with the same name.
///
/// It isn't synchronized.
class FileLock {
public:
    enum class Result {
        LOCKED,
        /// Locked by another process, or by another object of this process
        IN_USE,
        /// The file can't be created, or its file system has no locks
        UNAVAILABLE
    };

private:
    static constexpr int CLOSED = -1;

    std::filesystem::path path;
    int file = CLOSED;

public:
    explicit FileLock(std::filesystem::path path) : path(std::move(path)) {}

    FileLock(FileLock const&) = delete;
    auto operator=(FileLock const&) -> FileLock& = delete;

    ~FileLock() {
        if(file != CLOSED) {
#if defined(_WIN32)
            ::_close(file);
#else
            ::close(file);
#endif
        }
    }

    /// Doesn't wait, can be called again until it succeeds.
    [[nodiscard]]
    auto try_lock() -> Result {
        if(file != CLOSED) {
            return Result::LOCKED;
        }
#if defined(_WIN32)
        /// The file can't be opened twice, so no other lock is needed
        const auto error = ::_wsopen_s(&file, path.c_str(), _O_CREAT | _O_RDWR | _O_NOINHERIT, _SH_DENYRW, _S_IREAD | _S_IWRITE);
        if(error != 0) {
            file = CLOSED;
            return error == EACCES && std::filesystem::exists(path) ? Result::IN_USE : Result::UNAVAILABLE;
        }
#else
        constexpr int OWNER_AND_READERS = 0644;
        /// NOLINTNEXTLINE(cppcoreguidelines-pro-type-vararg) There is no other function to open a file without inheriting it
        const int descriptor = ::open(path.c_str(), O_CREAT | O_RDWR | O_CLOEXEC, OWNER_AND_READERS);
        if(descriptor == CLOSED) {
            return Result::UNAVAILABLE;
        }
        if(::flock(descriptor, LOCK_EX | LOCK_NB) != 0) {
            const bool is_in_use = errno == EWOULDBLOCK;
            ::close(descriptor);
            return is_in_use ? Result::IN_USE : Result::UNAVAILABLE;
        }
        file = descriptor;
#endif
        return Result::LOCKED;
    }
};

}    // namespace TimedAction
