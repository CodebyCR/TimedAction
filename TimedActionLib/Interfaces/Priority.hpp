//
// Created by Christoph Rohde on 27.12.26.
//

#pragma once

namespace TimedAction {

/// The importance of a job: if all threads are busy, more important jobs overtake less important ones.
enum class Priority {
    HIGH,
    MEDIUM,
    LOW,
    BACKGROUND
};

}    // namespace TimedAction
