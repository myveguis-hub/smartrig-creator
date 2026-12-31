// SPDX-License-Identifier: LGPL-2.1-only
#pragma once
#include "llfloater.h"
#include "smartrig_native.h"
#include <future>
class LLFloaterSmartRigCreator final : public LLFloater
{
public:
    explicit LLFloaterSmartRigCreator(const LLSD& key);
    bool postBuild() override;
    void draw() override;
private:
    void browse(const char* field);
    void rig();
    void capturePose();
    void status(const std::string& message);
    std::future<smartrig::Result> mJob;
    std::string mOutput;
    std::vector<smartrig::Pose> mPoses;
};
