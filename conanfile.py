from conan import ConanFile
from conan.tools.cmake import CMakeToolchain, CMakeDeps, cmake_layout


class BoltCliFfiConan(ConanFile):
    name = "bolt-cli-ffi"
    version = "0.1.0"
    settings = "os", "compiler", "build_type", "arch"
    requires = ["bolt/main@local/dev"]

    def layout(self):
        cmake_layout(self)

    def generate(self):
        deps = CMakeDeps(self)
        deps.generate()
        tc = CMakeToolchain(self)
        tc.generate()
