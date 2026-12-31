#include "smartrig_native.h"
#include <iostream>
int main(int argc,char**argv){try{if(argc!=5&&argc!=6)return 2;auto x=smartrig::rig_dae(argv[1],argv[2],argv[3],std::string(argv[4])=="legs",argc==6?argv[5]:"");std::cout<<"Vertices: "<<x.vertices<<" L/R "<<x.left<<"/"<<x.right<<" Center: "<<x.center<<" Cross: "<<x.cross<<" Max weights: "<<x.max_weights<<" Max distance: "<<x.max_distance<<"\n";return 0;}catch(const std::exception&e){std::cerr<<e.what()<<"\n";return 1;}}
