//
// Created by Christoph Rohde on 27.12.26.
//

#pragma once

/// The importance of a job: if all threads are busy, the most important job gets the next free thread.
enum class Priority {
    HIGH,
    MEDIUM,
    LOW,
    BACKGROUND
};
