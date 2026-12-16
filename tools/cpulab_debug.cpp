// SPDX-License-Identifier: GPL-2.0-only
// Usage: cpulab-debug [x86-16|x86-32|x86-64|arm32|thumb|arm64] [program.com]
#include "cpulab/core/DebugConsole.hpp"

#include <fstream>
#include <iostream>
#include <iterator>
#include <string>

int main(int argc, char** argv) {
    using cpulab::Mode;
    Mode mode = Mode::X86_16;
    if (argc > 1) {
        const std::string m = argv[1];
        if (m == "x86-32") {
            mode = Mode::X86_32;
        } else if (m == "x86-64") {
            mode = Mode::X86_64;
        } else if (m == "arm32") {
            mode = Mode::Arm32;
        } else if (m == "thumb") {
            mode = Mode::Thumb;
        } else if (m == "arm64") {
            mode = Mode::Arm64;
        } else if (m != "x86-16") {
            std::cerr << "Unknown mode " << m << '\n';
            return 2;
        }
    }
    auto machine = cpulab::Machine::create(mode);
    if (!machine) {
        std::cerr << machine.error() << '\n';
        return 1;
    }
    if (argc > 2) {
        std::ifstream file(argv[2], std::ios::binary);
        if (!file) {
            std::cerr << "Cannot open " << argv[2] << '\n';
            return 1;
        }
        const cpulab::Bytes bytes((std::istreambuf_iterator<char>(file)),
                                  std::istreambuf_iterator<char>());
        if (auto s = (*machine)->loadProgram(bytes); !s) {
            std::cerr << s.error() << '\n';
            return 1;
        }
    }
    cpulab::DebugConsole console(**machine);
    std::string line;
    std::cout << console.prompt() << std::flush;
    while (!console.quitRequested() && std::getline(std::cin, line)) {
        std::cout << console.execute(line);
        if (!console.quitRequested()) {
            std::cout << console.prompt() << std::flush;
        }
    }
    return 0;
}
