#include "../src/cloud.h"
#include "../src/net.h"
#include <SDL3/SDL.h>
#include <fstream>
#include <iostream>
#include <iterator>
#include <map>
namespace fs=std::filesystem;using std::string;int bad=0;
void wr(fs::path p,string s){std::ofstream f(p,std::ios::binary);f<<s<<string(20000,'x');}
string rd(fs::path p){std::ifstream f(p,std::ios::binary);string s((std::istreambuf_iterator<char>(f)),{});auto q=s.find("xxxx");return s.substr(0,q);}
string ls(fs::path d){string o;std::map<string,string>m;for(auto&e:fs::directory_iterator(d))m[e.path().filename().string()]=rd(e.path());for(auto&x:m)o+=x.first.substr(4,3)+"="+x.second+" ";return o;}
void ck(const char*w,string got,string want){bool ok=got==want;bad+=!ok;std::cout<<(ok?"ok   ":"FAIL ")<<w<<": "<<got<<(ok?"":"  expected "+want)<<"\n";}
int main(){fs::path R=fs::temp_directory_path()/"hoboken-cloud-test",A=R/"a",B=R/"b";fs::remove_all(R);for(auto&p:{A,B}){fs::create_directories(p/"saves");std::ofstream(p/"google-client.ini")<<"client_id=cid\nclient_secret=sec\n";}
 ck("md5",md5hex("abc"),"900150983cd24fb0d6963f7d28e17f72");
 wr(A/"saves/HOBO000.SAV","one");wr(B/"saves/HOBO000.SAV","two");std::ofstream(A/"saves/LEGEND.INI")<<"x";
 {Cloud a(A,A/"saves");a.signIn();bool shown=false;for(int i=0;i<150&&!a.signedIn();i++){SDL_Delay(100);if(a.state()==Cloud::WaitingForUser)shown=a.code()=="ABCD-EFGH";}ck("code shown",shown?"y":"n","y");ck("signed in",a.signedIn()?"y":"n","y");a.finish(8000);}
 fs::copy_file(A/"cloud.token",B/"cloud.token");fs::remove(A/"saves/LEGEND.INI");
 auto S=[](fs::path p,const char*del=nullptr){Cloud c(p,p/"saves");if(del){fs::remove(p/"saves"/del);c.deleted(del);}c.finish(15000);return c.state();};
 S(B);S(A);ck("first merge A",ls(A/"saves"),"000=one 001=two ");ck("first merge B",ls(B/"saves"),"000=one 001=two ");
 wr(A/"saves/HOBO000.SAV","one2");S(A);S(B);ck("update travels",ls(B/"saves"),"000=one2 001=two ");
 wr(A/"saves/HOBO001.SAV","AAA");wr(B/"saves/HOBO001.SAV","BBB");S(A);S(B);S(A);ck("conflict keeps both A",ls(A/"saves"),"000=one2 001=AAA 002=BBB ");ck("conflict keeps both B",ls(B/"saves"),"000=one2 001=AAA 002=BBB ");
 S(A,"HOBO000.SAV");S(B);ck("delete travels",ls(B/"saves"),"001=AAA 002=BBB ");
 fs::remove(A/"saves/HOBO001.SAV");S(A);ck("lost file comes back",ls(A/"saves"),"001=AAA 002=BBB ");
 fs::remove_all(A/"saves");fs::create_directories(A/"saves");S(A);ck("wiped folder restored",ls(A/"saves"),"001=AAA 002=BBB ");
 {NetRequest q;q.method="POST";q.url=string(SDL_getenv("HOBOKEN_CLOUD_TEST_URL"))+"/trash";netFetch(q);}S(A);S(B);ck("folder deleted in Drive: saves stay A",ls(A/"saves"),"001=AAA 002=BBB ");ck("folder deleted in Drive: saves stay B",ls(B/"saves"),"001=AAA 002=BBB ");
 ck("backup exists",fs::exists(B/"save-backups")?"y":"n","y");
#ifndef _WIN32
 char m[16];snprintf(m,16,"%o",(unsigned)fs::status(A/"cloud.token").permissions());ck("token mode",m,"600");
#endif

 std::cout<<(bad?"FAILED":"ALL OK")<<"\n";return bad;}
