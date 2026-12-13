// SPDX-License-Identifier: GPL-2.0-only
#pragma once

#include "CpuInfoPage.g.h"

namespace winrt::CpuLab::implementation {

struct CpuInfoPage : CpuInfoPageT<CpuInfoPage> {
    CpuInfoPage() = default;
    void InitializeComponent();
};

} // namespace winrt::CpuLab::implementation

namespace winrt::CpuLab::factory_implementation {

struct CpuInfoPage : CpuInfoPageT<CpuInfoPage, implementation::CpuInfoPage> {};

} // namespace winrt::CpuLab::factory_implementation
