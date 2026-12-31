#include "smartrig_native.h"
#include <fstream>
#include <iostream>
int main(int argc,char**argv){try{if(argc!=5)return 2;std::ifstream f(argv[4]);int n;f>>n;std::vector<smartrig::Pose> poses(n);for(auto& pose:poses){int m;f>>m;while(m--){std::string joint;f>>joint;std::array<double,16> x;for(auto& v:x)f>>v;pose.emplace(joint,x);}}
auto r=smartrig::rig_dae(argv[1],argv[2],argv[3],true,"",poses);
std::cout<<"poses: "<<r.poses<<" corrected: "<<r.corrected<<" warnings: "<<r.clearance_before<<" -> "<<r.clearance_after<<" cross: "<<r.cross<<"\n";return 0;}catch(const std::exception&e){std::cerr<<e.what()<<"\n";return 1;}}
