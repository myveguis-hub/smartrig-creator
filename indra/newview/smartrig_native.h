// SPDX-License-Identifier: LGPL-2.1-only
// SmartRig Creator: independent local COLLADA weight transfer.
#pragma once
#include <string>
#include <array>
#include <map>
#include <vector>
namespace smartrig {
using Pose = std::map<std::string,std::array<double,16>>; // Viewer world matrices, row-vector convention.
struct Result { std::size_t vertices{}, left{},right{},center{}, cross{}, max_weights{}, poses{}, corrected{}, clearance_before{},clearance_after{}; double max_distance{}; };
Result rig_dae(const std::string& reference,const std::string& garment,const std::string& output,bool separate_legs,const std::string& additional_reference={},const std::vector<Pose>& poses={});
}
