from conan import ConanFile
from conan.tools.cmake import cmake_layout

class Reminders(ConanFile):
    settings = "os", "compiler", "build_type", "arch"
    generators = "CMakeToolchain", "CMakeDeps"

    def requirements(self):
        self.requires("sqlite3/3.40.1")
    
    def layout(self):
        cmake_layout(self)
