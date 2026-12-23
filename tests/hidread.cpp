// Read only: asks the keyboard and the mouse for their current light settings. Changes nothing.
#include <windows.h>
#include <hidsdi.h>
#include <setupapi.h>
#include <cstdio>
#include <string>
#include <vector>
#pragma comment(lib,"hid.lib")
#pragma comment(lib,"setupapi.lib")
struct D{std::wstring p;USHORT vid,pid,up,u,feat;};
std::vector<D> list(){std::vector<D> v;GUID g;HidD_GetHidGuid(&g);HDEVINFO h=SetupDiGetClassDevsW(&g,0,0,DIGCF_PRESENT|DIGCF_DEVICEINTERFACE);SP_DEVICE_INTERFACE_DATA d={sizeof d};
 for(DWORD i=0;SetupDiEnumDeviceInterfaces(h,0,&g,i,&d);i++){BYTE b[2048];auto p=(PSP_DEVICE_INTERFACE_DETAIL_DATA_W)b;p->cbSize=sizeof*p;if(!SetupDiGetDeviceInterfaceDetailW(h,&d,p,sizeof b,0,0))continue;
  HANDLE f=CreateFileW(p->DevicePath,0,3,0,3,0,0);if(f==INVALID_HANDLE_VALUE)continue;HIDD_ATTRIBUTES a={sizeof a};HidD_GetAttributes(f,&a);PHIDP_PREPARSED_DATA pp;HIDP_CAPS c={};if(HidD_GetPreparsedData(f,&pp)){HidP_GetCaps(pp,&c);
   if(a.VendorID==0x258A){HIDP_VALUE_CAPS vc[16];USHORT n=16;if(HidP_GetValueCaps(HidP_Feature,vc,&n,pp)==HIDP_STATUS_SUCCESS)for(int k=0;k<n;k++)printf("258A feat len %u: report id 0x%02X count %u\n",c.FeatureReportByteLength,vc[k].ReportID,vc[k].ReportCount);}
   HidD_FreePreparsedData(pp);}
  v.push_back({p->DevicePath,a.VendorID,a.ProductID,c.UsagePage,c.Usage,c.FeatureReportByteLength});CloseHandle(f);}SetupDiDestroyDeviceInfoList(h);return v;}
int main(){for(auto&d:list()){
 if(d.vid==0x258A&&d.pid==0x002A&&d.feat==42){HANDLE f=CreateFileW(d.p.c_str(),GENERIC_READ|GENERIC_WRITE,3,0,3,0,0);BYTE b[42]={0x0A};BOOL ok=HidD_GetFeature(f,b,42);printf("KB open %d get 0x0A: %d err %lu\n",f!=INVALID_HANDLE_VALUE,ok,GetLastError());if(ok){for(BYTE x:b)printf("%02X ",x);puts("");}CloseHandle(f);}
 if(d.vid==0x1532&&d.pid==0x00A3&&d.feat==91){HANDLE f=CreateFileW(d.p.c_str(),0,3,0,3,0,0);printf("RZ open %d\n",f!=INVALID_HANDLE_VALUE);
  auto q=[&](BYTE cls,BYTE cmd,BYTE len,std::vector<BYTE> args){BYTE r[91]={};BYTE*x=r+1;x[1]=0x1F;x[5]=len;x[6]=cls;x[7]=cmd;for(size_t i=0;i<args.size();i++)x[8+i]=args[i];BYTE c=0;for(int i=2;i<88;i++)c^=x[i];x[88]=c;BOOL s=HidD_SetFeature(f,r,91);Sleep(40);BYTE o[91]={};BOOL g=HidD_GetFeature(f,o,91);printf("cls %02X cmd %02X set %d get %d status %02X args ",cls,cmd,s,g,o[1]);for(int i=0;i<14;i++)printf("%02X ",o[9+i]);puts("");};
  q(0x00,0x81,2,{});q(0x0F,0x84,3,{1,4});q(0x0F,0x82,12,{1,4});q(0x0F,0x80,50,{});q(0x04,0x85,7,{0});CloseHandle(f);}
}}
