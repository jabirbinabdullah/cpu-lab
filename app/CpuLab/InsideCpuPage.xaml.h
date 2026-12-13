// SPDX-License-Identifier: GPL-2.0-only
#pragma once

#include "InsideCpuPage.g.h"

namespace winrt::CpuLab::implementation {

struct InsideCpuPage : InsideCpuPageT<InsideCpuPage> {
    InsideCpuPage() = default;
};

} // namespace winrt::CpuLab::implementation

namespace winrt::CpuLab::factory_implementation {

struct InsideCpuPage : InsideCpuPageT<InsideCpuPage, implementation::InsideCpuPage> {};

} // namespace winrt::CpuLab::factory_implementation
