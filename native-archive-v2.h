#pragma once
#include <windows.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Storage.h>
#include <winrt/Windows.Storage.Streams.h>
#include <winrt/Windows.ApplicationModel.DataTransfer.h>
#include <string>
#include <vector>
#include <set>
#include <mutex>
#include <cstring>
namespace NativeArchive {
using namespace winrt;
inline BYTE* base{};
template<class T> T fn(size_t rva){return reinterpret_cast<T>(base+rva);}
template<class T> T& field(void* p,size_t off){return *reinterpret_cast<T*>(static_cast<BYTE*>(p)+off);}
template<class F,class...A> auto vm(void* p,size_t off,A...a){return reinterpret_cast<F>((*reinterpret_cast<void***>(p))[off/8])(p,a...);}
struct Vector{void** begin{};void** end{};void** cap{};};
struct Items : Vector {
 Items()=default;Items(Items const&)=delete;
 ~Items(){if(begin){fn<void(*)(void*,void*)>(0x445ac)(begin,end);fn<void(*)(void*,size_t)>(0x137e0)(begin,(cap-begin)*8);}}
 size_t size()const{return begin?end-begin:0;}
};
inline std::wstring idOf(void* item){GUID id{};check_hresult(vm<HRESULT(*)(void*,GUID*)>(item,0x30,&id));wchar_t name[40];StringFromGUID2(id,name,40);return name;}
inline thread_local bool copying=false;
using MoveFiles=void*(*)(void*,bool);
inline MoveFiles originalMoveFiles;
inline void* moveFiles(void* serializer,bool move){return copying?serializer:originalMoveFiles(serializer,move);}
inline bool matches(HMODULE module){
 base=reinterpret_cast<BYTE*>(module);auto nt=reinterpret_cast<IMAGE_NT_HEADERS64*>(base+reinterpret_cast<IMAGE_DOS_HEADER*>(base)->e_lfanew);auto dir=nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_DEBUG];
 const BYTE expected[]={0x52,0x53,0x44,0x53,0x16,0xae,0x15,0x34,0x26,0x62,0x9b,0xf5,0x77,0x60,0xfe,0x37,0x4e,0xf0,0xb2,0xe6,1,0,0,0};
 for(size_t i=0;i<dir.Size/sizeof(IMAGE_DEBUG_DIRECTORY);++i){auto d=reinterpret_cast<IMAGE_DEBUG_DIRECTORY*>(base+dir.VirtualAddress)+i;if(d->Type==IMAGE_DEBUG_TYPE_CODEVIEW&&d->SizeOfData>=sizeof(expected)&&!memcmp(base+d->AddressOfRawData,expected,sizeof(expected)))return true;}return false;
}
}
#include "native-archive-load.h"
namespace NativeArchive {
struct Archive {
 void* store{};std::set<std::wstring> ids;
 void open(wchar_t const* path,void* settings){
  store=fn<void*(*)(size_t)>(0x712c)(0x68);
  fn<void*(*)(void*,wchar_t const*,void**,bool)>(0x5d56c)(store,path,&settings,true);
  fn<void(*)(void*)>(0x6eb78)(store);
 }
 void load(Items& items){loadParallel(store,items);ids.clear();for(auto p=items.begin;p!=items.end;++p)ids.insert(idOf(*p));}
 void save(void* item){
  auto id=idOf(item);
  if(ids.contains(id)){fn<void(*)(void*,void*)>(0x71e50)(store,item);return;}
  alignas(16) BYTE result[0xf8]{};
  struct CopyScope{CopyScope(){copying=true;}~CopyScope(){copying=false;}}scope; fn<void*(*)(void*,void*,void*)>(0x6f650)(store,result,item);
  fn<void(*)(void*)>(0x5e69c)(result);ids.insert(id);
 }
 void remove(GUID const* first,GUID const* last){
  if(first==last)return;
  struct GuidVector {GUID const* begin;GUID const* end;GUID const* cap;} guids{first,last,last};
  Vector strings{};fn<void*(*)(void*,void*)>(0x61a34)(&strings,&guids);
  void* result{};fn<void*(*)(void*,void**,Vector*)>(0x6d490)(store,&result,&strings);
  fn<void(*)(void*)>(0x3d8f8)(&strings);
  Windows::Foundation::IAsyncAction action{result,take_ownership_from_abi};action.get();
  for(auto p=first;p!=last;++p){wchar_t name[40];StringFromGUID2(*p,name,40);ids.erase(name);}
 }
 void reset(){fn<void(*)(void*)>(0x6ff30)(store);ids.clear();}
};
}
