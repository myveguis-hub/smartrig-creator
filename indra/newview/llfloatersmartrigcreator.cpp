// SPDX-License-Identifier: LGPL-2.1-only
#include "llviewerprecompiledheaders.h"
#include "llfloatersmartrigcreator.h"
#include "llbutton.h"
#include "llcheckboxctrl.h"
#include "llfilepicker.h"
#include "llfloaterreg.h"
#include "lllineeditor.h"
#include "lltextbox.h"
#include <chrono>
#include <filesystem>
#include <sstream>
LLFloaterSmartRigCreator::LLFloaterSmartRigCreator(const LLSD& key): LLFloater(key) {}
bool LLFloaterSmartRigCreator::postBuild()
{
    getChild<LLButton>("reference_browse")->setClickedCallback([this](){browse("reference_path");});
    getChild<LLButton>("garment_browse")->setClickedCallback([this](){browse("garment_path");});
    getChild<LLButton>("rig_button")->setClickedCallback([this](){rig();});
    getChild<LLButton>("preview_button")->setClickedCallback([](){LLFloaterReg::showInstance("local_mesh_floater");});
    return true;
}
void LLFloaterSmartRigCreator::browse(const char* field)
{
    auto& picker=LLFilePicker::instance();
    if(picker.getOpenFile(LLFilePicker::FFLOAD_COLLADA))
        getChild<LLLineEditor>(field)->setText(picker.getFirstFile());
}
void LLFloaterSmartRigCreator::status(const std::string& message)
{
    getChild<LLTextBox>("status")->setText(message);
}
void LLFloaterSmartRigCreator::rig()
{
    if(mJob.valid())return;
    auto reference=getChild<LLLineEditor>("reference_path")->getText();
    auto garment=getChild<LLLineEditor>("garment_path")->getText();
    if(reference.empty()||garment.empty()){status("Choose a weighted devkit DAE and an aligned garment DAE.");return;}
    bool legs=getChild<LLCheckBoxCtrl>("separate_legs")->get();
    auto p=std::filesystem::u8path(garment);
    auto raw=p.stem().u8string();
    auto dest=p.parent_path()/std::filesystem::u8path(std::string(raw.begin(),raw.end())+"-SmartRig.dae");
    auto dest_utf8=dest.u8string();
    mOutput=std::string(dest_utf8.begin(),dest_utf8.end());
    auto output=mOutput;
    getChild<LLButton>("rig_button")->setEnabled(false);
    status("Computing weights locally. Please wait...");
    mJob=std::async(std::launch::async,[reference,garment,output,legs](){return smartrig::rig_dae(reference,garment,output,legs);});
}
void LLFloaterSmartRigCreator::draw()
{
    if(mJob.valid()&&mJob.wait_for(std::chrono::seconds(0))==std::future_status::ready)
    {
        try{
            auto r=mJob.get();
            std::ostringstream s;
            s<<"Saved: "<<mOutput<<"\n"<<r.vertices<<" vertices; max "<<r.max_weights<<" influences.\n";
            if(r.left||r.right)s<<"Leg isolation: "<<r.left<<" left, "<<r.right<<" right; "<<r.cross<<" opposite-side weights.\n";
            s<<"Open Local Mesh to preview. Pose/shape validation is not yet automatic.";
            status(s.str());
        }catch(const std::exception& e){status(std::string("Rig stopped: ")+e.what());}
        getChild<LLButton>("rig_button")->setEnabled(true);
    }
    LLFloater::draw();
}
