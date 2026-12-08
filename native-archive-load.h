#pragma once
#include <thread>
#include <atomic>
namespace NativeArchive {
struct MetadataList {
 BYTE* begin{};BYTE* end{};BYTE* cap{};
 ~MetadataList(){if(begin){for(auto p=begin;p<end;p+=0x50)fn<void(*)(void*)>(0x6c0e4)(p);fn<void(*)(void*,size_t)>(0x137e0)(begin,cap-begin);}}
 size_t size()const{return begin?(end-begin)/0x50:0;}
};
inline wchar_t const* stringData(void* value){return field<size_t>(value,24)<8?reinterpret_cast<wchar_t const*>(value):field<wchar_t const*>(value,0);}
inline void* loadOne(BYTE* metadata,std::wstring const& folder){
 alignas(16) BYTE deserializer[0x70]{};fn<void*(*)(void*)>(0x5d7f4)(deserializer);
 struct Destroy{void* p;~Destroy(){fn<void(*)(void*)>(0x6c10c)(p);}}destroy{deserializer};
 void* unique{};fn<void*(*)(void**)>(0x6a8e8)(&unique);
 void* shared[2]{};fn<void*(*)(void*,void**)>(0x6902c)(shared,&unique);
 void* package{};std::wstring path=folder+L"\\"+stringData(metadata);
 fn<void*(*)(void*,void**,wchar_t const*,int,void*)>(0x8b0ac)(deserializer,&package,path.c_str(),0,shared);
 struct Release{IUnknown*p;~Release(){if(p)p->Release();}}packageRelease{static_cast<IUnknown*>(package)};
 void* item{};check_hresult(fn<HRESULT(*)(void**)>(0x5a66c)(&item));
 GUID id{};check_hresult(CLSIDFromString(stringData(metadata),&id));
 check_hresult(vm<HRESULT(*)(void*,GUID const*)>(item,0x38,&id));
 check_hresult(vm<HRESULT(*)(void*,unsigned)>(item,0x58,field<unsigned>(metadata,0x28)));
 auto timestamp=fn<uint64_t(*)(int64_t)>(0x23648)(field<int64_t>(metadata,0x20));
 check_hresult(vm<HRESULT(*)(void*,uint64_t)>(item,0x48,timestamp));
 check_hresult(vm<HRESULT(*)(void*,void*)>(item,0x68,package));
 auto memory=fn<uint64_t(*)(void*)>(0x68a40)(deserializer);auto serialized=fn<uint64_t(*)(void*)>(0x68aec)(deserializer);
 check_hresult(vm<HRESULT(*)(void*,uint64_t)>(item,0x88,memory));
 check_hresult(vm<HRESULT(*)(void*,uint64_t)>(item,0x98,serialized));
 if(field<size_t>(metadata+0x30,0x10)){winrt::hstring cloud(stringData(metadata+0x30));check_hresult(vm<HRESULT(*)(void*,void*)>(item,0xf0,winrt::get_abi(cloud)));}
 return item;
}
struct LoadContext{BYTE*metadata;std::wstring const*folder;void*item{};};
inline bool loadCxx(LoadContext*ctx)noexcept{try{ctx->item=loadOne(ctx->metadata,*ctx->folder);return true;}catch(...){return false;}}
inline bool loadProtected(LoadContext*ctx){__try{return loadCxx(ctx);}__except(GetExceptionCode()==0xe06d7363?EXCEPTION_EXECUTE_HANDLER:EXCEPTION_CONTINUE_SEARCH){return false;}}
inline void loadParallel(void* store,Items& items){
 auto session=field<void*>(store,0x18);auto lock=reinterpret_cast<SRWLOCK*>(static_cast<BYTE*>(session)+0x60);MetadataList metadata;bool present=false;
 AcquireSRWLockExclusive(lock);fn<void*(*)(void*,void*,bool*)>(0x6f494)(session,&metadata,&present);ReleaseSRWLockExclusive(lock);
 if(!present||!metadata.size())return;
 winrt::Windows::Storage::StorageFolder folder{nullptr};winrt::copy_from_abi(folder,field<void*>(session,0x28));std::wstring path(folder.Path());
 std::vector<void*> results(metadata.size());std::atomic<size_t> next{};std::atomic<bool> failed{};
 auto work=[&]{winrt::init_apartment(winrt::apartment_type::multi_threaded);for(;;){auto i=next.fetch_add(1);if(i>=results.size())break;LoadContext ctx{metadata.begin+i*0x50,&path};if(loadProtected(&ctx))results[i]=ctx.item;else failed=true;}winrt::uninit_apartment();};
 std::vector<std::thread> workers;for(size_t i=0;i<std::min<size_t>(8,results.size());++i)workers.emplace_back(work);for(auto&t:workers)t.join();
 for(auto item:results)if(item){if(items.end==items.cap)fn<void*(*)(Vector*,void**,void**)>(0x5b2c0)(&items,items.end,&item);else{static_cast<IUnknown*>(item)->AddRef();*items.end++=item;}static_cast<IUnknown*>(item)->Release();}
 if(failed)winrt::throw_hresult(E_FAIL);
}
}
