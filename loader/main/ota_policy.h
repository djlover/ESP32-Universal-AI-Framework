#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
// Strict release sequence and exact profile/project/channel binding.
static inline bool ota_policy_allows(uint32_t current, uint32_t candidate,
 const char *project, const char *expected_project,
 const char *profile, const char *expected_profile,
 const char *channel, const char *expected_channel)
{
 return candidate > current && candidate != UINT32_MAX &&
 project && expected_project && profile && expected_profile && channel && expected_channel &&
 strcmp(project, expected_project)==0 && strcmp(profile, expected_profile)==0 &&
 strcmp(channel, expected_channel)==0;
}
