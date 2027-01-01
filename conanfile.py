"""Conan package of the header-only library.

    conan create . --test-folder=tests/InstallTest --settings=compiler.cppstd=23

Afterwards, other projects can use it with find_package(TimedAction).
"""

import re
from pathlib import Path

from conan import ConanFile
from conan.tools.build import check_min_cppstd
from conan.tools.files import copy
from conan.tools.layout import basic_layout


class TimedActionRecipe(ConanFile):
    name = "timed-action"
    description = "A header-only C++23 job scheduler with cron, time zones and no dependencies."
    license = "MIT"
    url = "https://github.com/CodebyCR/TimedAction"
    homepage = "https://github.com/CodebyCR/TimedAction"
    topics = ("scheduler", "cron", "jobs", "header-only")

    package_type = "header-library"
    settings = "os", "arch", "compiler", "build_type"
    exports_sources = "TimedActionLib/*.hpp", "LICENSE.md"
    no_copy_source = True

    def set_version(self):
        """The version is only written in the CMakeLists.txt."""
        text = (Path(self.recipe_folder) / "CMakeLists.txt").read_text(encoding="utf-8")
        parts = [re.search(rf"PROJECT_VERSION_{part} (\d+)", text)[1] for part in ("MAJOR", "MINOR", "PATCH")]
        self.version = self.version or ".".join(parts)

    def layout(self):
        basic_layout(self)

    def validate(self):
        check_min_cppstd(self, 23)

    def package_id(self):
        # The headers are the same for all systems and compilers
        self.info.clear()

    def package(self):
        copy(self, "LICENSE.md", self.source_folder, str(Path(self.package_folder) / "licenses"))
        copy(self, "TimedActionLib/*.hpp", self.source_folder, str(Path(self.package_folder) / "include"))

    def package_info(self):
        self.cpp_info.bindirs = []
        self.cpp_info.libdirs = []
        self.cpp_info.set_property("cmake_file_name", "TimedAction")
        self.cpp_info.set_property("cmake_target_name", "TimedAction::TimedActionLib")
        if self.settings.os in ("Linux", "FreeBSD"):
            self.cpp_info.system_libs = ["pthread"]
