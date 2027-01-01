#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <objbase.h>
#include <cstdint>
#include <new>
#include <string>
#include <string_view>
#include <vector>
#include "ManagementLayer.h"
#include "ModelCatalogue.h"
#include "LocalModelImportPolicy.h"
#include "WindowsModelStore.h"
#include "WindowsFileHash.h"
#pragma comment(lib,"ole32.lib")
namespace WhisperDesktop::WindowsModelImporter {
 enum class Status:std::uint8_t{Imported,AlreadyImported,Cancelled,Failed};
 struct Result{Status status=Status::Failed;HRESULT error=E_FAIL;std::wstring path;std::string sha256;std::uint64_t bytes=0;ModelCatalogue::FileFormat format=ModelCatalogue::FileFormat::ClassicGgml;};
 using ProgressCallback=bool(*)(std::uint64_t,std::uint64_t,bool,void*) noexcept;
 struct FileHandle{HANDLE value=INVALID_HANDLE_VALUE;explicit FileHandle(HANDLE h=INVALID_HANDLE_VALUE)noexcept:value(h){}FileHandle(const FileHandle&)=delete;FileHandle&operator=(const FileHandle&)=delete;~FileHandle(){if(value!=INVALID_HANDLE_VALUE)CloseHandle(value);}};
 struct TemporaryFile{HANDLE value=INVALID_HANDLE_VALUE;std::wstring path;bool keep=false;~TemporaryFile(){if(value!=INVALID_HANDLE_VALUE)CloseHandle(value);if(!keep&&!path.empty())DeleteFileW(path.c_str());}};
 inline HRESULT lastError()noexcept{DWORD e=GetLastError();return HRESULT_FROM_WIN32(e==ERROR_SUCCESS?ERROR_GEN_FAILURE:e);}
 inline bool hasExtension(const std::wstring&p,const wchar_t*e)noexcept{auto at=p.find_last_of(L'.');return at!=std::wstring::npos&&CompareStringOrdinal(p.c_str()+at,-1,e,-1,TRUE)==CSTR_EQUAL;}
 inline HRESULT verifyFile(const std::wstring&path,std::string_view expected,ModelCatalogue::FileFormat expectedFormat,std::uint64_t&bytes,std::string*actualDigest=nullptr,const std::atomic<bool>*cancellation=nullptr)noexcept{
  bytes=0;if((expected.size()!=12&&expected.size()!=64)||!ModelCatalogue::isHex(expected,expected.size()))return E_INVALIDARG;
  const std::size_t slash=path.find_last_of(L'\\');if(slash==std::wstring::npos)return E_INVALIDARG;HANDLE directory=INVALID_HANDLE_VALUE;HRESULT directoryHr=WindowsModelStore::openManagedDirectory(path.substr(0,slash),directory);if(FAILED(directoryHr))return directoryHr;FileHandle directoryGuard(directory);
  HANDLE raw=INVALID_HANDLE_VALUE;HRESULT openHr=WindowsFileHash::openRegularFileForRead(path,raw);if(FAILED(openHr))return openHr;FileHandle f(raw);
  LARGE_INTEGER size{};if(!GetFileSizeEx(f.value,&size))return lastError();if(size.QuadPart<4)return HRESULT_FROM_WIN32(ERROR_BAD_FORMAT);bytes=static_cast<std::uint64_t>(size.QuadPart);
  std::uint32_t magic=0;DWORD read=0;if(!ReadFile(f.value,&magic,sizeof(magic),&read,nullptr))return lastError();if(read!=sizeof(magic))return HRESULT_FROM_WIN32(ERROR_BAD_FORMAT);
  bool bin=expectedFormat==ModelCatalogue::FileFormat::ClassicGgml;if((bin&&!hasExtension(path,L".bin"))||(!bin&&!hasExtension(path,L".gguf")))return HRESULT_FROM_WIN32(ERROR_BAD_FORMAT);
  ModelCatalogue::FileFormat actual{};if(LocalModelImportPolicy::inspect(bin?".bin":".gguf",magic,actual)!=LocalModelImportPolicy::Check::Accepted||actual!=expectedFormat)return HRESULT_FROM_WIN32(ERROR_BAD_FORMAT);
  std::string digest;HRESULT hr=WindowsFileHash::sha256FileHandle(f.value,digest,cancellation);if(FAILED(hr))return hr;if(actualDigest)*actualDigest=digest;return ModelCatalogue::equalsHexNoCase(expected,std::string_view(digest).substr(0,expected.size()))?S_OK:HRESULT_FROM_WIN32(ERROR_CRC);
 }
 inline HRESULT makeTemporaryFile(const std::wstring&dir,TemporaryFile&t){for(unsigned i=0;i<8;++i){GUID id{};HRESULT hr=CoCreateGuid(&id);if(FAILED(hr))return hr;wchar_t text[40]{};if(!StringFromGUID2(id,text,static_cast<int>(_countof(text))))return HRESULT_FROM_WIN32(ERROR_GEN_FAILURE);
  t.path=dir;if(!t.path.empty()&&t.path.back()!=L'\\')t.path.push_back(L'\\');t.path+=L"local-import-";t.path+=text;t.path+=L".part";
  t.value=CreateFileW(t.path.c_str(),GENERIC_READ|GENERIC_WRITE|DELETE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_TEMPORARY|FILE_FLAG_SEQUENTIAL_SCAN,nullptr);if(t.value!=INVALID_HANDLE_VALUE)return S_OK;DWORD e=GetLastError();if(e!=ERROR_FILE_EXISTS&&e!=ERROR_ALREADY_EXISTS)return HRESULT_FROM_WIN32(e);}return HRESULT_FROM_WIN32(ERROR_FILE_EXISTS);}
 inline Result importFileToDirectory(const std::wstring&sourcePath,const std::wstring&dir,const CancellationToken&cancel,ProgressCallback progress=nullptr,void*context=nullptr)noexcept{
  Result r;try{if(cancel.requested()){r.status=Status::Cancelled;r.error=HRESULT_FROM_WIN32(ERROR_CANCELLED);return r;}HANDLE managedDirectory=INVALID_HANDLE_VALUE;r.error=WindowsModelStore::openManagedDirectory(dir,managedDirectory);if(FAILED(r.error))return r;FileHandle directoryGuard(managedDirectory);
   HANDLE raw=CreateFileW(sourcePath.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_SEQUENTIAL_SCAN,nullptr);if(raw==INVALID_HANDLE_VALUE){r.error=lastError();return r;}FileHandle source(raw);BY_HANDLE_FILE_INFORMATION info{};
   if(!GetFileInformationByHandle(source.value,&info)){r.error=lastError();return r;}if((info.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT))!=0){r.error=HRESULT_FROM_WIN32(ERROR_INVALID_DATA);return r;}
   LARGE_INTEGER size{};if(!GetFileSizeEx(source.value,&size)){r.error=lastError();return r;}if(size.QuadPart<4){r.error=HRESULT_FROM_WIN32(ERROR_BAD_FORMAT);return r;}r.bytes=static_cast<std::uint64_t>(size.QuadPart);
   std::string ext;if(hasExtension(sourcePath,L".bin"))ext=".bin";else if(hasExtension(sourcePath,L".gguf"))ext=".gguf";else{r.error=HRESULT_FROM_WIN32(ERROR_BAD_FORMAT);return r;}
   std::uint32_t magic=0;DWORD read=0;if(!ReadFile(source.value,&magic,sizeof(magic),&read,nullptr)){r.error=lastError();return r;}if(read!=sizeof(magic)||LocalModelImportPolicy::inspect(ext,magic,r.format)!=LocalModelImportPolicy::Check::Accepted){r.error=HRESULT_FROM_WIN32(ERROR_BAD_FORMAT);return r;}
   ULARGE_INTEGER free{};if(GetDiskFreeSpaceExW(dir.c_str(),&free,nullptr,nullptr)&&free.QuadPart<r.bytes){r.error=HRESULT_FROM_WIN32(ERROR_DISK_FULL);return r;}
   TemporaryFile temp;r.error=makeTemporaryFile(dir,temp);if(FAILED(r.error))return r;LARGE_INTEGER start{};if(!SetFilePointerEx(source.value,start,nullptr,FILE_BEGIN)){r.error=lastError();return r;}
   std::vector<BYTE> buffer(1u<<20);std::uint64_t copied=0;for(;;){if(cancel.requested()){r.status=Status::Cancelled;r.error=HRESULT_FROM_WIN32(ERROR_CANCELLED);return r;}DWORD count=0;if(!ReadFile(source.value,buffer.data(),static_cast<DWORD>(buffer.size()),&count,nullptr)){r.error=lastError();return r;}if(!count)break;
    DWORD off=0;while(off<count){DWORD written=0;if(!WriteFile(temp.value,buffer.data()+off,count-off,&written,nullptr)||!written){r.error=lastError();return r;}off+=written;}copied+=count;if(progress&&!progress(copied,r.bytes,true,context)){r.status=Status::Cancelled;r.error=HRESULT_FROM_WIN32(ERROR_CANCELLED);return r;}}
   if(copied!=r.bytes){r.error=HRESULT_FROM_WIN32(ERROR_HANDLE_EOF);return r;}if(!FlushFileBuffers(temp.value)){r.error=lastError();return r;}r.error=WindowsFileHash::sha256FileHandle(temp.value,r.sha256);if(FAILED(r.error))return r;
   std::string leaf=LocalModelImportPolicy::managedFileName(r.sha256,r.format);std::wstring wide;
   if(leaf.empty()||!WindowsModelStore::toWideUtf8(leaf,wide)){r.error=E_INVALIDARG;return r;}r.path=dir;if(!r.path.empty()&&r.path.back()!=L'\\')r.path.push_back(L'\\');r.path+=wide;
   DWORD attrs=GetFileAttributesW(r.path.c_str());if(attrs!=INVALID_FILE_ATTRIBUTES){std::uint64_t existing=0;r.error=verifyFile(r.path,r.sha256,r.format,existing);if(SUCCEEDED(r.error)){r.status=Status::AlreadyImported;r.bytes=existing;return r;}r.error=HRESULT_FROM_WIN32(ERROR_FILE_EXISTS);return r;}
   DWORD e=GetLastError();if(e!=ERROR_FILE_NOT_FOUND&&e!=ERROR_PATH_NOT_FOUND){r.error=HRESULT_FROM_WIN32(e);return r;}if(cancel.requested()){r.status=Status::Cancelled;r.error=HRESULT_FROM_WIN32(ERROR_CANCELLED);return r;}
   HRESULT publishHr=WindowsModelStore::renameOpenFileNoReplace(temp.value,managedDirectory,wide);if(FAILED(publishHr)){e=HRESULT_FACILITY(publishHr)==FACILITY_WIN32?HRESULT_CODE(publishHr):ERROR_GEN_FAILURE;if(e==ERROR_FILE_EXISTS||e==ERROR_ALREADY_EXISTS){std::uint64_t existing=0;r.error=verifyFile(r.path,r.sha256,r.format,existing);if(SUCCEEDED(r.error)){r.status=Status::AlreadyImported;r.bytes=existing;return r;}}r.error=publishHr;return r;}
   temp.keep=true;r.status=Status::Imported;r.error=S_OK;return r;
  }catch(const std::bad_alloc&){r.error=E_OUTOFMEMORY;return r;}catch(...){r.error=E_UNEXPECTED;return r;}
 }
 inline Result importFile(const std::wstring&sourcePath,const CancellationToken&cancel,ProgressCallback progress=nullptr,void*context=nullptr)noexcept{
  Result result;if(cancel.requested()){result.status=Status::Cancelled;result.error=HRESULT_FROM_WIN32(ERROR_CANCELLED);return result;}
  std::wstring dir;result.error=WindowsModelStore::modelDirectory(dir);if(FAILED(result.error))return result;
  return importFileToDirectory(sourcePath,dir,cancel,progress,context);
 }
}
