// SPDX-License-Identifier: LGPL-2.1-only
// SmartRig Creator: independent local COLLADA weight transfer.
#pragma once
#include <string>
namespace smartrig {
struct Result { std::size_t vertices{}, left{},right{},center{}, cross{}, max_weights{}; double max_distance{}; };
Result rig_dae(const std::string& reference,const std::string& garment,const std::string& output,bool separate_legs);
}
