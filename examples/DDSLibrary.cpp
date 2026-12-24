/*
 * DDSLibrary.cpp
 *
 * Purpose:
 *   Implement dynamic loading and unloading of the
 *   Double Dummy Solver library.
 *
 *   Resolve exported functions and provide access
 *   through a reusable C++ interface.
 *
 * Created: 24 December 2026
 * Author: Malcolm Corney
 */

#include "DDSLibrary.h"

#include <stdexcept>
#include <system_error>

// Locate an exported DLL function and convert it to its declared type
template<typename Function>
Function loadFunction(HMODULE library, const char* name)
{
	FARPROC address = GetProcAddress(library, name);
	if (address == nullptr)
	{
		const DWORD error = GetLastError();
		throw std::system_error(error, std::system_category(), name);
	}
	using GenericFunction = void (*)();
	auto generic = reinterpret_cast<GenericFunction>(address);
	return reinterpret_cast<Function>(generic);
}

// Constructor
DDSLibrary::DDSLibrary(const wchar_t* dllPath)
{
	// reject a missing or empty library pathname
	if (dllPath == nullptr || *dllPath == 0) {
		throw std::invalid_argument("A DDS library path is required");
	}

	// Load the spcified DLL
	library = LoadLibraryW(dllPath);
	if (library == nullptr)
	{
		const DWORD error = GetLastError();
		throw std::system_error(error, std::system_category(), "LoadLibraryW");
	}

	try
	{
	// Locate the exported GetDDSInfo function
		getInfoFunction = loadFunction<decltype(&GetDDSInfo)>(library, "GetDDSInfo");
		setMaxThreadsFunction = loadFunction<decltype(&SetMaxThreads)>(library, "SetMaxThreads");
	}
	catch (...)
	{
		// Release the library
		FreeLibrary(library);
		throw;
	}
}

// Destructor
DDSLibrary::~DDSLibrary()
{
	FreeLibrary(library);
}

// Retrieve the current DDS configuration
DDSInfo DDSLibrary::getInfo() const
{
	DDSInfo info{};
	getInfoFunction(&info);
	return info;
}

void DDSLibrary::setMaxThreads(int count) const
{
	setMaxThreadsFunction(count);
}
