#include "common.hpp"
#ifdef _WIN32
int wmain(int argc,wchar_t** argv){ch::console_init();ch::V args;for(int i=0;i<argc;++i)args.push_back(ch::u8(ch::P(argv[i])));return ch::entry(args);}
#else
int main(int argc,char** argv){ch::console_init();return ch::entry(ch::V(argv,argv+argc));}
#endif
