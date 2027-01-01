//
// Created by Christoph Rohde on 27.12.26.
//

#include "TimedActionLib/Notification/NotificationCenter.hpp"
#include "TimedActionLib/Scheduler/HotFolder.hpp"
#include "TimedActionLib/Scheduler/Scheduler.hpp"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <memory>
#include <thread>

using namespace TimedAction;


/// Processes each file which is put into a folder.
auto main() -> int {
    const auto folder = std::filesystem::temp_directory_path() / "TimedAction_WatchFolder";
    std::filesystem::create_directories(folder);

    const auto hot_folder = std::make_shared<HotFolder>(
            folder,
            [](std::filesystem::path const& file, JobLog& log) {
                log.INFO("Import " + file.filename().string());
                std::filesystem::remove(file);
            },
            Priority::MEDIUM,
            std::chrono::milliseconds(200));

    /// Is called for each processed file
    const auto id = NotificationCenter::get_instance()->subscribe([](JobLog const& log) {
        Console::print_line(log.get_name() + (log.has_failed() ? " has failed." : " is finished."));
    });

    const auto scheduler = Scheduler::get_instance();
    scheduler->add(hot_folder);
    scheduler->start();

    std::ofstream(folder / "first.txt") << "content";
    std::ofstream(folder / "second.txt") << "content";
    std::this_thread::sleep_for(std::chrono::seconds(2));

    scheduler->drop(hot_folder);
    scheduler->stop();
    NotificationCenter::get_instance()->unsubscribe(id);
    std::filesystem::remove_all(folder);

    return 0;
}
