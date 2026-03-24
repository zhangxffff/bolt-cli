from conan import ConanFile
from conan.tools.cmake import CMake, CMakeDeps, CMakeToolchain, cmake_layout


class BoltCliConan(ConanFile):
    name = "bolt-cli"
    version = "0.1.0"
    package_type = "application"

    settings = "os", "arch", "compiler", "build_type"
    options = {"with_tests": [True, False]}
    default_options = {
        "with_tests": True,
        "bolt/*:enable_testutil": False,
        "bolt/*:enable_substrait": True,
    }

    exports_sources = (
        "CMakeLists.txt",
        "cpp/*",
        "docs/*",
        "rust/*",
        "scripts/*",
        ".gitignore",
    )

    def requirements(self):
        self.requires("bolt/main@local/dev")
        self.requires("gflags/2.2.2")

    def build_requirements(self):
        if self.options.with_tests:
            self.test_requires("gtest/1.17.0")

    def layout(self):
        cmake_layout(self, build_folder="_build")

    def generate(self):
        tc = CMakeToolchain(self, generator="Ninja")
        tc.variables["BUILD_TESTING"] = bool(self.options.with_tests)
        tc.generate()
        CMakeDeps(self).generate()

    def build(self):
        cmake = CMake(self)
        cmake.configure()
        cmake.build()
