// Private Windows Double Shot setup; keeps the existing GamePad stream as the sole host.
#pragma once
#include "Common/socket.h"
#include <bcrypt.h>
#include <iphlpapi.h>
#include <wincrypt.h>
#include <fstream>
#include <wx/choicdlg.h>
#include <wx/msgdlg.h>
#include "input/InputManager.h"
#include "Cafe/OS/libs/coreinit/HomeSession.h"

namespace DoubleShotSetup {
inline wxArrayString PrivateAddresses()
{
	std::vector<IP_ADAPTER_ADDRESSES> buffer(64);
	ULONG bytes=static_cast<ULONG>(buffer.size()*sizeof(buffer.front()));
	constexpr ULONG flags=GAA_FLAG_SKIP_ANYCAST|GAA_FLAG_SKIP_MULTICAST|GAA_FLAG_SKIP_DNS_SERVER|GAA_FLAG_INCLUDE_GATEWAYS;
	auto status=GetAdaptersAddresses(AF_INET,flags,nullptr,buffer.data(),&bytes);
	if(status==ERROR_BUFFER_OVERFLOW)
	{
		buffer.resize((bytes+sizeof(buffer.front())-1)/sizeof(buffer.front()));
		status=GetAdaptersAddresses(AF_INET,flags,nullptr,buffer.data(),&bytes);
	}
	wxArrayString addresses;
	if(status!=NO_ERROR) return addresses;
	for(auto* nick=buffer.data(); nick; nick=nick->Next)
	{
		if(nick->OperStatus!=IfOperStatusUp) continue;
		for(auto* entry=nick->FirstUnicastAddress; entry; entry=entry->Next)
		{
			const auto* socket=entry->Address.lpSockaddr;
			if(!socket || socket->sa_family!=AF_INET) continue;
			const auto ip=ntohl(reinterpret_cast<const sockaddr_in*>(socket)->sin_addr.S_un.S_addr);
			if((ip>>24)!=10 && (ip>>20)!=0xac1 && (ip>>16)!=0xc0a8) continue;
			const auto address=wxString::FromUTF8(fmt::format("{}.{}.{}.{}",ip>>24,(ip>>16)&255,(ip>>8)&255,ip&255));
			if(addresses.Index(address)==wxNOT_FOUND)
			{
				if(nick->FirstGatewayAddress) addresses.Insert(address,0);
				else addresses.Add(address);
			}
		}
	}
	return addresses;
}

inline std::string LoadOrCreateCode(const fs::path& path)
{
	if(fs::exists(path))
	{
		const auto size=fs::file_size(path);
		if(!size || size>4096) throw std::runtime_error("Invalid saved CemuX pairing file");
		std::vector<BYTE> buffer(static_cast<size_t>(size));
		std::ifstream file(path,std::ios::binary);
		if(!file.read(reinterpret_cast<char*>(buffer.data()),buffer.size()))
			throw std::runtime_error("Could not read the saved connection code");
		DATA_BLOB input{static_cast<DWORD>(buffer.size()),buffer.data()},plain{};
		if(!CryptUnprotectData(&input,nullptr,nullptr,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&plain))
			throw std::runtime_error("This Windows account could not open the saved connection code");
		std::string code(reinterpret_cast<const char*>(plain.pbData),plain.cbData);
		SecureZeroMemory(plain.pbData,plain.cbData);
		LocalFree(plain.pbData);
		if(code.size()!=32 || code.find_first_not_of("0123456789ABCDEF")!=std::string::npos)
			throw std::runtime_error("Invalid saved CemuX connection code");
		return code;
	}
	std::array<UCHAR,16> key{};
	if(BCryptGenRandom(nullptr,key.data(),static_cast<ULONG>(key.size()),BCRYPT_USE_SYSTEM_PREFERRED_RNG)<0)
		throw std::runtime_error("Could not generate a connection code");
	std::string code;
	for(auto byte:key) fmt::format_to(std::back_inserter(code),"{:02X}",byte);
	SecureZeroMemory(key.data(),key.size());
	DATA_BLOB input{static_cast<DWORD>(code.size()),reinterpret_cast<BYTE*>(code.data())},sealed{};
	if(!CryptProtectData(&input,L"Double Shot for CemuX",nullptr,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&sealed))
		throw std::runtime_error("Could not protect the connection code");
	const auto temp=fs::path(path.wstring()+L".tmp");
	std::ofstream output(temp,std::ios::binary|std::ios::trunc);
	output.write(reinterpret_cast<const char*>(sealed.pbData),sealed.cbData);
	LocalFree(sealed.pbData);
	output.close();
	if(!output || !MoveFileExW(temp.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))
		throw std::runtime_error("Could not save the connection code");
	return code;
}

inline void Configure(const std::string& code, const std::wstring& address)
{
	const auto evidence=ActiveSettings::GetUserDataPath()/"double-shot-capture";
	const auto wide_code=std::wstring(code.begin(),code.end());
	if(_wputenv_s(L"CEMUX_OFFLINE_DRC_FRAMES",L"1400") ||
	   _wputenv_s(L"CEMUX_OFFLINE_DRC_WARMUP_MS",L"0") ||
	   _wputenv_s(L"CEMUX_OFFLINE_DRC_BIDI",L"1") ||
	   _wputenv_s(L"CEMUX_ALLY_CODE",wide_code.c_str()) ||
	   _wputenv_s(L"CEMUX_ALLY_BIND",address.c_str()) ||
	   _wputenv_s(L"CEMUX_OFFLINE_DRC_LIVE",evidence.c_str()))
		throw std::runtime_error("Could not configure the Double Shot host");
}

inline void Restore()
{
	if(coreinit::NativeHomeSession::IsHelperStartup() || std::getenv("CEMUX_ALLY_CODE") ||
	   std::getenv("CEMUX_OFFLINE_DRC_LIVE") || std::getenv("CEMUX_OFFLINE_DRC_CAPTURE")) return;
	try
	{
		const auto path=ActiveSettings::GetUserDataPath()/"double-shot-host.dpapi";
		if(!fs::exists(path)) return;
		// Keep the saved identity across launches, including changes of LAN address.
		const auto* bind=_wgetenv(L"CEMUX_ALLY_BIND");
		std::wstring address;
		if(bind && *bind) address=bind;
		else
		{
			const auto addresses=PrivateAddresses();
			if(addresses.empty()) throw std::runtime_error("No private LAN address is available for Double Shot");
			address=addresses[0].ToStdWstring();
		}
		Configure(LoadOrCreateCode(path),address);
		cemuLog_log(LogType::Force,"Double Shot: restored saved host setup; stream starts with the game");
	}
	catch(const std::exception& error)
	{
		cemuLog_log(LogType::Force,"Double Shot: could not restore host setup: {}",error.what());
	}
}

inline void Open(wxWindow* owner)
{
	const auto addresses=PrivateAddresses();
	if(addresses.empty())
	{
		wxMessageBox("No private LAN address was found. Connect the PC and Ally to the same network.",
			"Double Shot",wxOK|wxICON_WARNING,owner);
		return;
	}
	wxString address=addresses[0];
	if(addresses.size()>1)
	{
		wxSingleChoiceDialog select(owner,"Choose the PC address on the Ally's network.","Double Shot",addresses);
		select.SetSelection(0);
		if(select.ShowModal()!=wxID_OK) return;
		address=select.GetStringSelection();
	}
	try
	{
		const auto data=ActiveSettings::GetUserDataPath();
		const auto code=LoadOrCreateCode(data/"double-shot-host.dpapi");
		Configure(code,address.ToStdWstring());
		const auto first=InputManager::instance().get_controller(0);
		const bool occupied=first && first->type()!=EmulatedController::VPAD;
		wxMessageDialog details(owner,
			"On the Ally, select the CemuX tab.\n\nHost IP: "+address+"\nCode: "+wxString::FromUTF8(code)+
			"\n\nStart the game to connect. "+(occupied?
			wxString("Controller 1 is another controller type. Choose Wii U GamePad in Input Settings before connecting; other players will not be replaced."):
			wxString("Double Shot automatically uses Controller 1 while connected and restores its physical profile on disconnect. Buttons can be assigned or swapped in Double Shot and mapped in CemuX Input Settings.")),
			"Double Shot for CemuX",wxOK|wxICON_INFORMATION);
		details.ShowModal();
	}
	catch(const std::exception& error)
	{
		wxMessageBox(wxString::FromUTF8(error.what()),"Double Shot",wxOK|wxICON_WARNING,owner);
	}
}
}
