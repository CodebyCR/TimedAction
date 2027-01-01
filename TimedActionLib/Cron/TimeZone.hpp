//
// Created by Christoph Rohde on 27.12.26.
//

#pragma once

#include "LocalTime.hpp"
#include <algorithm>
#include <chrono>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>

/// The standard library of Visual Studio knows the time zones of Windows, the other systems contain the database as files.
#if defined(_WIN32) && defined(__cpp_lib_chrono) && __cpp_lib_chrono >= 201907L
#define TIMED_ACTION_USE_STD_TIME_ZONES
#include <map>
#else
#include "TimeZoneData.hpp"
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <system_error>
#include <vector>
#endif

namespace TimedAction {

/// ### TimeZone
/// Conversions between the wall clock time of a time zone and the system time.
///
/// The default one is the local time zone.
///
/// Example: `TimeZone("America/New_York")`
class TimeZone {
private:
#if defined(TIMED_ACTION_USE_STD_TIME_ZONES)
    using Data = std::chrono::time_zone;
#else
    using Data = TimeZoneData;
#endif

    /// Empty for the local time zone
    std::string name;
    std::shared_ptr<Data const> data;

    /// The name is a part of a path, so it must not leave the folder of the database.
    [[nodiscard]]
    static auto is_valid(std::string_view const name) -> bool {
        const auto is_allowed = [](char const character) {
            return (character >= 'a' && character <= 'z') || (character >= 'A' && character <= 'Z') ||
                    (character >= '0' && character <= '9') || std::string_view("/_+-").contains(character);
        };
        return !name.empty() && !name.starts_with('/') && std::ranges::all_of(name, is_allowed);
    }

#if defined(TIMED_ACTION_USE_STD_TIME_ZONES)
    [[nodiscard]]
    static auto load(std::string const& name) -> std::shared_ptr<Data const> {
        try {
            /// The database of the standard library is never deleted
            return {std::chrono::locate_zone(name), [](Data const*) {}};
        }
        catch(std::runtime_error const& error) {
            throw std::invalid_argument("The time zone '" + name + "' can't be loaded: " + error.what());
        }
    }

    /// `get_info` is slow on Windows, but its result is valid until the next clock change.
    /// Each thread has its own results, so no lock is needed.
    [[nodiscard]]
    static auto get_cached_offset(Data const& zone, std::chrono::sys_seconds const& time_point) -> std::chrono::seconds {
        struct Offset {
            std::chrono::sys_seconds begin;
            std::chrono::sys_seconds end;
            std::chrono::seconds value;
        };
        thread_local auto offsets = std::map<Data const*, Offset>();

        const auto entry = offsets.find(&zone);
        if(entry != offsets.end() && time_point >= entry->second.begin && time_point < entry->second.end) {
            return entry->second.value;
        }
        const auto info = zone.get_info(time_point);
        offsets.insert_or_assign(&zone, Offset{.begin = info.begin, .end = info.end, .value = info.offset});
        return info.offset;
    }
#else
    [[nodiscard]]
    static auto get_folders() -> std::vector<std::filesystem::path> {
        auto result = std::vector<std::filesystem::path>{"/usr/share/zoneinfo", "/usr/lib/zoneinfo", "/usr/share/lib/zoneinfo"};
        if(const auto* const folder = std::getenv("TZDIR")) {
            result.insert(result.begin(), folder);
        }
        return result;
    }

    [[nodiscard]]
    static auto load(std::string const& name) -> std::shared_ptr<Data const> {
        for(auto const& folder: get_folders()) {
            auto error = std::error_code();
            const auto path = folder / name;
            if(!std::filesystem::is_regular_file(path, error)) {
                continue;
            }
            auto file = std::ifstream(path, std::ios::binary);
            const auto content = std::string(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
            try {
                return std::make_shared<Data const>(content);
            }
            catch(std::invalid_argument const& exception) {
                throw std::invalid_argument("The time zone '" + name + "' can't be loaded: " + exception.what());
            }
        }
        throw std::invalid_argument("The time zone '" + name + "' is unknown or the system has no time zone database.");
    }
#endif

    /// Systems with an older database (Windows Server 2022) only know the name before the renaming in 2022.
    [[nodiscard]]
    static auto load_or_renamed(std::string const& name) -> std::shared_ptr<Data const> {
        if(name != "Europe/Kyiv") {
            return load(name);
        }
        try {
            return load(name);
        }
        catch(std::invalid_argument const&) {
            return load("Europe/Kiev");
        }
    }

public:
    /// The local time zone
    TimeZone() = default;

    /// A time zone of the IANA database, throws a `std::invalid_argument` if it is unknown.
    explicit TimeZone(std::string_view const name) : name(name) {
        if(!is_valid(name)) {
            throw std::invalid_argument("'" + this->name + "' is not a valid name of a time zone.");
        }
        data = load_or_renamed(this->name);
    }

    /// Two time zones are equal if they have the same name.
    friend auto operator==(TimeZone const& lhs, TimeZone const& rhs) -> bool {
        return lhs.name == rhs.name;
    }

    /// `local` for the local time zone.
    [[nodiscard]]
    auto get_name() const -> std::string {
        return data ? name : "local";
    }

    /// The difference between the wall clock time and UTC at the given time point.
    [[nodiscard]]
    auto get_utc_offset(std::chrono::sys_seconds const& time_point) const -> std::chrono::seconds {
        if(!data) {
            return LocalTime::from_system_time(time_point).time_since_epoch() - time_point.time_since_epoch();
        }
#if defined(TIMED_ACTION_USE_STD_TIME_ZONES)
        return get_cached_offset(*data, time_point);
#else
        return data->get_utc_offset(time_point);
#endif
    }

    /// The wall clock time at the given time point, truncated to seconds.
    [[nodiscard]]
    auto from_system_time(std::chrono::system_clock::time_point const& time_point) const -> std::chrono::local_seconds {
        const auto seconds = std::chrono::floor<std::chrono::seconds>(time_point);
        return std::chrono::local_seconds{seconds.time_since_epoch() + get_utc_offset(seconds)};
    }

    /// The current wall clock time, truncated to seconds.
    [[nodiscard]]
    auto now() const -> std::chrono::local_seconds {
        return from_system_time(std::chrono::system_clock::now());
    }

    /// Converts a wall clock time with the given UTC offset.
    /// Returns `std::nullopt` if the clock doesn't show this time with the offset.
    [[nodiscard]]
    auto to_system_time(std::chrono::local_seconds const& local_time, std::chrono::seconds const& utc_offset) const
            -> std::optional<std::chrono::sys_seconds> {
        const auto time_point = std::chrono::sys_seconds{local_time.time_since_epoch() - utc_offset};
        return from_system_time(time_point) == local_time
                ? std::optional(time_point)
                : std::nullopt;
    }

    /// The result of the conversion of a wall clock time.
    struct SystemTime {
        std::chrono::sys_seconds time_point;

        /// `false` if the clock skips this time (start of the daylight saving time).
        bool exists;
    };

    /// Converts a wall clock time.
    ///
    /// - If the clock shows it twice (end of the daylight saving time), the first time point is returned.
    /// - If the clock skips it (start of the daylight saving time), it is shifted by the skipped time:
    ///   `02:30` becomes `03:30`.
    [[nodiscard]]
    auto to_system_time(std::chrono::local_seconds const& local_time) const -> SystemTime {
        const auto as_utc = std::chrono::sys_seconds{local_time.time_since_epoch()};
        const auto offset_before = get_utc_offset(as_utc - std::chrono::days{1});
        const auto offset_after = get_utc_offset(as_utc + std::chrono::days{1});

        if(const auto time_point = to_system_time(local_time, offset_before)) {
            return {.time_point = *time_point, .exists = true};
        }
        if(const auto time_point = to_system_time(local_time, offset_after)) {
            return {.time_point = *time_point, .exists = true};
        }
        return {.time_point = std::chrono::sys_seconds{local_time.time_since_epoch() - offset_before}, .exists = false};
    }

    /// Deprecated names, they are removed before version 1.0
    /// NOLINTBEGIN(readability-identifier-naming)
    [[deprecated("Use get_name().")]] [[nodiscard]]
    auto getName() const -> std::string {
        return get_name();
    }
    /// NOLINTEND(readability-identifier-naming)
};

}    // namespace TimedAction
