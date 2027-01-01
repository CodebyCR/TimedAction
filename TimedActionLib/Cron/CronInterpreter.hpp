//
// Created by Christoph Rohde on 28.12.22.
//

#pragma once

#include "Cron.hpp"
#include <array>
#include <ctime>
#include <iomanip>
#include <iostream>
#include <span>
#include <sstream>
#include <string>
#include <string_view>

namespace TimedAction {

namespace CronInterpreter {

    /// @param index The value of `tm_mon`: 0 is January. Throws a `std::out_of_range` if it is invalid.
    [[nodiscard]]
    static auto get_month_from_index(const int index) -> std::string_view {
        constexpr auto MONTHS = std::array<std::string_view, 12>{
                "January", "February", "March", "April", "May", "June",
                "July", "August", "September", "October", "November", "December"};

        return MONTHS.at(index);
    }


    /// Returns the count of time points and a table with them
    [[nodiscard]]
    static auto get_info(std::span<std::tm const> const time_points) -> std::string {
        auto ss = std::stringstream();
        ss << "Valid entries: " << time_points.size() << std::endl;
        ss << "\n\nHour Minute Second DayOfMonth     Month Year" << std::endl;
        ss << "------------------------------------------------" << std::endl;

        for(auto const& time_struct: time_points) {
            ss << std::setfill(' ') << std::setw(4) << time_struct.tm_hour << ' '
               << std::setfill(' ') << std::setw(6) << time_struct.tm_min << ' '
               << std::setfill(' ') << std::setw(6) << time_struct.tm_sec << ' '
               << std::setfill(' ') << std::setw(10) << time_struct.tm_mday << ' '
               << std::setfill(' ') << std::setw(9) << get_month_from_index(time_struct.tm_mon) << ' '
               << std::setfill(' ') << std::setw(4) << time_struct.tm_year + 1900
               << std::endl;
        }

        return ss.str();
    }

    /// Prints one time point per line
    static auto pretty_print(std::span<std::tm const> const time_points) -> void {
        for(auto const& time_struct: time_points) {
            std::cout << std::put_time(&time_struct, "%Y-%m-%d %H:%M:%S") << std::endl;
        }
    }


    /// ### This function is for debugging purposes.
    ///
    /// It shows all the extracted values from the cron string,
    /// which are used to calculate the time points
    static auto each_print(Cron const& cron) -> void {
        const auto print_values = [](std::string_view title, std::span<int const> const values) {
            std::cout << title << ":\n\t";
            for(auto const& value: values) {
                std::cout << value << ' ';
            }
            std::cout << std::endl;
        };

        print_values("Second", cron.get_second_times());
        print_values("Minute", cron.get_minute_times());
        print_values("Hour", cron.get_hour_times());
        print_values("Day of month", cron.get_day_of_month_times());
        print_values("Month", cron.get_month_times());
        print_values("Year", cron.get_year_times());
        print_values("Allowed Weekdays", cron.get_weekday_times());
        std::cout << std::endl;
    }

}    // namespace CronInterpreter

}    // namespace TimedAction
