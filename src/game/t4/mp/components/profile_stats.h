#pragma once

#include "pch.h"

namespace t4
{
namespace mp
{
void ProfileStats_OnMenuOpen();

// Per-profile offline stats (port of MW2's offline stats files: one local file per signed-in profile that is
// loaded when the profile signs in and written back when the stats change).
class profile_stats : public Module
{
  public:
    profile_stats();
    ~profile_stats();

    const char *get_name() override
    {
        return "profile_stats";
    }
};
} // namespace mp
} // namespace t4
