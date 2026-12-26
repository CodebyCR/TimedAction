//
// Created by Christoph Rohde on 28.12.22.
//

#pragma once

#include "Cron.hpp"
#include <array>
#include <ctime>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string_view>
#include <vector>


namespace CronInterpreter {

    static auto get_month_from_index(const int index) -> std::string_view {
        constexpr auto months = std::array<std::string_view, 12>{
                "January", "February", "March", "April", "May", "June",
                "July", "August", "September", "October", "November", "December"};

        return months.at(index);
    }


    /// Prints the time points in a table
    static auto get_info(std::vector<std::tm> const& timePoints) -> std::string {
        std::cout << "Valid entries: " << timePoints.size() << std::endl;

        auto ss = std::stringstream();
        ss << "\n\nHour Minute Second DayOfMonth     Month Year" << std::endl;
        ss << "------------------------------------------------" << std::endl;

        for(auto const& timeStruct: timePoints) {
            ss << std::setfill(' ') << std::setw(4) << timeStruct.tm_hour << ' '
               << std::setfill(' ') << std::setw(6) << timeStruct.tm_min << ' '
               << std::setfill(' ') << std::setw(6) << timeStruct.tm_sec << ' '
               << std::setfill(' ') << std::setw(10) << timeStruct.tm_mday << ' '
               << std::setfill(' ') << std::setw(9) << get_month_from_index(timeStruct.tm_mon) << ' '
               << std::setfill(' ') << std::setw(4) << timeStruct.tm_year + 1900
               << std::endl;
        }

        return ss.str();
    }

    static auto pretty_print(std::vector<std::tm>& timePoints) -> void {
        for(auto& timeStruct: timePoints) {
            std::time_t time = std::mktime(&timeStruct);
            std::cout << std::ctime(&time);
        }
    }


    /// <h3>This function is for debugging purposes.</h3>
    /// <br/>
    /// It shows all the extracted values from the cron string,
    /// which are used to calculate the time points
    static auto each_print(Cron const& cron) -> void {
        const auto print_values = [](std::string_view title, std::vector<int> const& values) {
            std::cout << title << ":\n\t";
            for(auto const& value: values) {
                std::cout << value << ' ';
            }
            std::cout << std::endl;
        };

        print_values("Second", cron.getSecondTimes());
        print_values("Minute", cron.getMinuteTimes());
        print_values("Hour", cron.getHourTimes());
        print_values("Day of month", cron.getDayOfMonthTimes());
        print_values("Month", cron.getMonthTimes());
        print_values("Year", cron.getYearTimes());
        print_values("Allowed Weekdays", cron.getWeekDayTimes());
        std::cout << std::endl;
    }

}    // namespace CronInterpreter
