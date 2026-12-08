#pragma once
#include "native-archive-v2.h"
#include "clipboard-paths.h"
#include <atomic>
namespace NativeArchive {
inline Archive archive;
inline std::recursive_mutex mutex;
inline bool restored=false; inline bool failed=false;
inline std::wstring statusPath=CLIPBOARD_ROOT L"\\AppData\\PersistenceStatus.ini";
inline void status(wchar_t const*value){WritePrivateProfileStringW(L"Persistence",L"State",value,statusPath.c_str());wchar_t n[30];_snwprintf_s(n,_TRUNCATE,L"%zu",archive.ids.size());WritePrivateProfileStringW(L"Persistence",L"StoredItems",n,statusPath.c_str());}
using Operation=void(*)(void*);
inline bool invokeCxx(Operation op,void*ctx)noexcept{try{op(ctx);return true;}catch(...){return false;}}
inline bool invokeSeh(Operation op,void*ctx){__try{return invokeCxx(op,ctx);}__except(GetExceptionCode()==0xe06d7363?EXCEPTION_EXECUTE_HANDLER:EXCEPTION_CONTINUE_SEARCH){return false;}}
inline void invoke(Operation op,void*ctx){if(failed)return;if(!invokeSeh(op,ctx)){failed=true;status(L"Error");Wh_Log(L"Persistence stopped after a storage error; native clipboard remains available");}}
inline std::wstring archivePath=CLIPBOARD_ROOT L"\\AppData\\PersistentHistory";
inline void open(void* buffer){if(!archive.store)archive.open(archivePath.c_str(),field<void*>(buffer,0xb0));}
inline bool pinned(void* item){bool value=false;check_hresult(vm<HRESULT(*)(void*,bool*)>(item,0xa0,&value));return value;}
inline GUID itemGuid(void* item){GUID id{};check_hresult(vm<HRESULT(*)(void*,GUID*)>(item,0x30,&id));return id;}
inline void* find(void* buffer,GUID const& id){auto v=reinterpret_cast<Vector*>(static_cast<BYTE*>(buffer)+0x68);for(auto p=v->begin;p!=v->end;++p)if(itemGuid(*p)==id)return *p;return nullptr;}
inline void append(Vector* v,void* item){if(v->end==v->cap)fn<void*(*)(Vector*,void**,void**)>(0x5b2c0)(v,v->end,&item);else {static_cast<IUnknown*>(item)->AddRef();*v->end++=item;}}
using Ensure=void(*)(void*);
using Add=HRESULT(*)(void*,void*,unsigned char,GUID const*,void*,void**);
using Remove=void(*)(void*,Vector const*);
using Clear=HRESULT(*)(void*,unsigned char);
using Delete=HRESULT(*)(void*,GUID const*,unsigned char,void**);
using Unpin=void(*)(void*,GUID const*);
inline Ensure originalEnsure;
inline Add originalAdd;
inline Remove originalRemove;
inline Clear originalClear;inline Delete originalDelete;
inline Unpin originalUnpin,originalPin;
inline void bootstrap(void* buffer){
 if(restored)return;open(buffer);
 Items saved;archive.load(saved);
 auto bufferLock=reinterpret_cast<SRWLOCK*>(static_cast<BYTE*>(buffer)+0x60);AcquireSRWLockExclusive(bufferLock);struct Unlock{SRWLOCK*value;~Unlock(){ReleaseSRWLockExclusive(value);}}unlock{bufferLock};
 auto v=reinterpret_cast<Vector*>(static_cast<BYTE*>(buffer)+0x68);
 for(auto p=v->begin;p!=v->end;++p)if(!pinned(*p))archive.save(*p);
 size_t loaded=0;for(auto p=saved.begin;p!=saved.end;++p)if(!find(buffer,itemGuid(*p))){append(v,*p);++loaded;}
 fn<void(*)(Vector*)>(0x63640)(v);
 unsigned count=0;uint64_t bytes=0;std::vector<GUID> drop;
 auto out=v->begin;
 for(auto p=v->begin;p!=v->end;++p){uint64_t size=0;check_hresult(vm<HRESULT(*)(void*,uint64_t*)>(*p,0x80,&size));if(pinned(*p)||(count<256&&bytes+size<=256ull*1024*1024)){if(!pinned(*p)){++count;bytes+=size;}*out++=*p;}else{drop.push_back(itemGuid(*p));static_cast<IUnknown*>(*p)->Release();}}
 v->end=out;if(!drop.empty())archive.remove(drop.data(),drop.data()+drop.size());restored=true;
 status(L"Ready");Wh_Log(L"Native persistent history ready: restored=%zu, retained=%u",loaded,count);
}
inline void ensure(void* buffer){std::lock_guard lock(mutex);originalEnsure(buffer);invoke(bootstrap,buffer);}
struct SaveContext{void*buffer;void*item;};
inline void saveOperation(void*ptr){auto&ctx=*static_cast<SaveContext*>(ptr);if(!pinned(ctx.item)&&find(ctx.buffer,itemGuid(ctx.item))){open(ctx.buffer);archive.save(ctx.item);}}
inline HRESULT add(void* buffer,void* view,unsigned char current,GUID const* id,void* cloudId,void** output){
 std::lock_guard lock(mutex);HRESULT hr=originalAdd(buffer,view,current,id,cloudId,output);if(SUCCEEDED(hr)&&output&&*output){SaveContext ctx{buffer,*output};invoke(saveOperation,&ctx);}return hr;
}
struct RemoveContext{GUID const*first;GUID const*last;};
inline void removeOperation(void*ptr){auto&ctx=*static_cast<RemoveContext*>(ptr);if(archive.store)archive.remove(ctx.first,ctx.last);}
inline void remove(void* buffer,Vector const* ids){
 std::lock_guard lock(mutex);originalRemove(buffer,ids);RemoveContext ctx{reinterpret_cast<GUID const*>(ids->begin),reinterpret_cast<GUID const*>(ids->end)};invoke(removeOperation,&ctx);
}
inline void resetOperation(void*buffer){open(buffer);archive.reset();restored=true;status(L"Ready");}
inline HRESULT clear(void* buffer,unsigned char all){std::lock_guard lock(mutex);HRESULT hr=originalClear(buffer,all);if(SUCCEEDED(hr))invoke(resetOperation,buffer);return hr;}
inline HRESULT deleteItem(void* buffer,GUID const* id,unsigned char everywhere,void** output){std::lock_guard lock(mutex);HRESULT hr=originalDelete(buffer,id,everywhere,output);if(SUCCEEDED(hr)&&!find(buffer,*id)){RemoveContext ctx{id,id+1};invoke(removeOperation,&ctx);}return hr;}
inline void pin(void* buffer,GUID const* id){std::lock_guard lock(mutex);struct Scope{bool previous=copying;Scope(){copying=true;}~Scope(){copying=previous;}}scope;originalPin(buffer,id);}
inline void unpin(void* buffer,GUID const* id){
 std::lock_guard lock(mutex);struct Scope{bool previous=copying;Scope(){copying=true;}~Scope(){copying=previous;}}scope;originalUnpin(buffer,id);AcquireSRWLockShared(reinterpret_cast<SRWLOCK*>(static_cast<BYTE*>(buffer)+0x60));auto item=find(buffer,*id);if(item)static_cast<IUnknown*>(item)->AddRef();ReleaseSRWLockShared(reinterpret_cast<SRWLOCK*>(static_cast<BYTE*>(buffer)+0x60));if(item){SaveContext ctx{buffer,item};invoke(saveOperation,&ctx);static_cast<IUnknown*>(item)->Release();}
}
inline bool install(HMODULE module){
 if(!matches(module)){Wh_Log(L"Persistence requires the verified cbdhsvc.dll build");return false;}
 struct H{size_t rva;void*hook;void**original;};H hooks[]={
 {0x6f60c,(void*)moveFiles,(void**)&originalMoveFiles},{0x61108,(void*)ensure,(void**)&originalEnsure},
 {0x5fee0,(void*)add,(void**)&originalAdd},{0x6293c,(void*)remove,(void**)&originalRemove},
 {0x60b80,(void*)clear,(void**)&originalClear},{0x60dc0,(void*)deleteItem,(void**)&originalDelete},{0x620f8,(void*)pin,(void**)&originalPin},{0x66a28,(void*)unpin,(void**)&originalUnpin}};
 for(auto const&h:hooks)if(!Wh_SetFunctionHook(base+h.rva,h.hook,h.original))return false;return true;
}
}
