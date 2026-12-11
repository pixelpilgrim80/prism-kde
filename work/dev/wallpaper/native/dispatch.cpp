#include <cstring>
int r79_legacy_main(int,char**);int r79_worker_main(int,char**);
int main(int argc,char**argv){if(argc>1&&std::strcmp(argv[1],"--lab-color-worker")==0){return r79_worker_main(argc-1,argv+1);}return r79_legacy_main(argc,argv);}
