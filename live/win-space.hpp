#pragma once
#include <wrl/client.h>
#include <vss.h>
#include <vsmgmt.h>
// Optional read-only diagnostics on a verified local volume. The values
// describe the OS view and must never be subtracted directly from the map.
namespace volume_report {
using Microsoft::WRL::ComPtr;
using reader::B;
struct Counters {
    B signature=0x47504131,elevated=0,ntfsCode=0,mftValid=0,cluster=0,recordSize=0;
    B vssCode=0,areas=0,allocated=0,used=0,otherSources=0,volumeUsed=0,free=0,reserve=0;
    B mftAllocated=0,logAllocated=0,bitmapAllocated=0,usnAllocated=0,secureAllocated=0;
};
static_assert(sizeof(Counters)==19*8);
static HRESULT vss(Counters& c,const wchar_t* drive){
    wchar_t guid[100]{};
    if(!GetVolumeNameForVolumeMountPointW(drive,guid,100))return HRESULT_FROM_WIN32(GetLastError());
    HRESULT hr=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
    if(FAILED(hr))return hr;
    hr=CoInitializeSecurity(nullptr,-1,nullptr,nullptr,RPC_C_AUTHN_LEVEL_PKT_PRIVACY,
        RPC_C_IMP_LEVEL_IMPERSONATE,nullptr,EOAC_NONE,nullptr);
    if(FAILED(hr)&&hr!=RPC_E_TOO_LATE)return hr;
    ComPtr<IVssSnapshotMgmt> mgmt;
    hr=CoCreateInstance(__uuidof(VssSnapshotMgmt),nullptr,CLSCTX_LOCAL_SERVER,IID_PPV_ARGS(&mgmt));
    if(FAILED(hr))return hr;
    constexpr GUID provider{0xb5946137,0x7b9f,0x4925,{0xaf,0x80,0x51,0xab,0xd6,0x0b,0x20,0xd5}};
    ComPtr<IVssDifferentialSoftwareSnapshotMgmt> diff;
    hr=mgmt->GetProviderMgmtInterface(provider,__uuidof(IVssDifferentialSoftwareSnapshotMgmt),
        reinterpret_cast<IUnknown**>(diff.GetAddressOf()));
    if(FAILED(hr))return hr;
    ComPtr<IVssEnumMgmtObject> it;
    hr=diff->QueryDiffAreasOnVolume(guid,&it);
    if(FAILED(hr))return hr;
    if(!it)return hr==S_FALSE?S_OK:E_UNEXPECTED;
    for(;;){
        VSS_MGMT_OBJECT_PROP v{};ULONG n=0;
        hr=it->Next(1,&v,&n);
        if(FAILED(hr))return hr;
        if(!n)return S_OK;
        if(v.Type!=VSS_MGMT_OBJECT_DIFF_AREA)return E_UNEXPECTED;
        auto& a=v.Obj.DiffArea;
        bool ok=a.m_pwszVolumeName&&a.m_pwszDiffAreaVolumeName&&
            !_wcsicmp(guid,a.m_pwszDiffAreaVolumeName)&&a.m_llUsedDiffSpace>=0&&
            a.m_llUsedDiffSpace<=a.m_llAllocatedDiffSpace;
        if(ok){
            ++c.areas;c.allocated+=a.m_llAllocatedDiffSpace;c.used+=a.m_llUsedDiffSpace;
            if(_wcsicmp(guid,a.m_pwszVolumeName))++c.otherSources;
        }
        CoTaskMemFree(a.m_pwszVolumeName);CoTaskMemFree(a.m_pwszDiffAreaVolumeName);
        if(!ok)return E_UNEXPECTED;
    }
}
static B allocation(const wchar_t* path){
    HANDLE h=CreateFileW(path,FILE_READ_ATTRIBUTES,7,nullptr,OPEN_EXISTING,
        FILE_FLAG_BACKUP_SEMANTICS|FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_OPEN_NO_RECALL,nullptr);
    if(h==INVALID_HANDLE_VALUE)return UINT64_MAX;
    FILE_STANDARD_INFO s{};
    bool ok=GetFileInformationByHandleEx(h,FileStandardInfo,&s,sizeof(s))!=0;
    CloseHandle(h);
    return ok?B(s.AllocationSize.QuadPart):UINT64_MAX;
}
static void counters(const reader::Path& root){
    _setmode(_fileno(stdout),_O_BINARY);
    Counters c{};
    TOKEN_ELEVATION token{};DWORD n=0;
    if(GetTokenInformation(GetCurrentProcessToken(),TokenElevation,&token,sizeof(token),&n))c.elevated=token.TokenIsElevated;
    const auto drive=root.substr(4);
    wchar_t fs[32]{};
    if(c.elevated&&drive.size()==3&&GetDriveTypeW(drive.c_str())==DRIVE_FIXED&&
        GetVolumeInformationW(drive.c_str(),nullptr,0,nullptr,nullptr,nullptr,fs,32)&&!_wcsicmp(fs,L"NTFS")){
        const reader::Path device=L"\\\\.\\"+drive.substr(0,2);
        HANDLE h=CreateFileW(device.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_EXISTING,0,nullptr);
        NTFS_VOLUME_DATA_BUFFER a{};
        if(h==INVALID_HANDLE_VALUE||!DeviceIoControl(h,FSCTL_GET_NTFS_VOLUME_DATA,nullptr,0,&a,sizeof(a),&n,nullptr))
            c.ntfsCode=GetLastError();
        else{c.mftValid=a.MftValidDataLength.QuadPart;c.cluster=a.BytesPerCluster;c.recordSize=a.BytesPerFileRecordSegment;}
        if(h!=INVALID_HANDLE_VALUE)CloseHandle(h);
        c.mftAllocated=allocation((root+L"$MFT").c_str());
        c.logAllocated=allocation((root+L"$LogFile").c_str());
        c.bitmapAllocated=allocation((root+L"$Bitmap").c_str());
        c.usnAllocated=allocation((root+L"$Extend\\$UsnJrnl:$J").c_str());
        c.secureAllocated=allocation((root+L"$Secure:$SDS").c_str());
        c.vssCode=DWORD(vss(c,drive.c_str()));
    }else c.ntfsCode=c.vssCode=ERROR_ACCESS_DENIED;
    B s[5]{};reader::space(root,s);
    c.volumeUsed=s[2];c.free=s[3];c.reserve=s[4];
    if(fwrite(&c,1,sizeof(c),stdout)!=sizeof(c)||fflush(stdout))std::_Exit(12);
}
}
