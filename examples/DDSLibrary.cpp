/*
 * SPDX-License-Identifier: Apache-2.0
 *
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
#include <string>

// Locate an exported DLL function and convert it to its declared type
template<typename Function>
Function loadFunction(HMODULE library, const char *name) {
	FARPROC address = GetProcAddress(library, name);
	if (address == nullptr) {
		const DWORD error = GetLastError();
		throw std::system_error(error, std::system_category(), name);
	}
	using GenericFunction = void (*)();
	auto generic = reinterpret_cast<GenericFunction>(address);
	return reinterpret_cast<Function>(generic);
}

// Constructor
DDSLibrary::DDSLibrary(const wchar_t *dllPath) {
	// reject a missing or empty library pathname
	if (dllPath == nullptr || *dllPath == 0) {
		throw std::invalid_argument("A DDS library path is required");
	}

	// Load the spcified DLL
	library = LoadLibraryW(dllPath);
	if (library == nullptr) {
		const DWORD error = GetLastError();
		throw std::system_error(error, std::system_category(), "LoadLibraryW");
	}

	try {
		// Locate the exported GetDDSInfo function
		getInfoFunction = loadFunction<decltype(&GetDDSInfo)>(library,
				"GetDDSInfo");
		setMaxThreadsFunction = loadFunction<decltype(&SetMaxThreads)>(library,
				"SetMaxThreads");
		calcDDtableFunction = loadFunction<decltype(&CalcDDtable)>(library,
				"CalcDDtable");
		calcAllTablesFunction = loadFunction<decltype(&CalcAllTables)>(library, "CalcAllTables");
	} catch (...) {
		// Release the library
		FreeLibrary(library);
		throw;
	}
}

// Destructor
DDSLibrary::~DDSLibrary() {
	FreeLibrary(library);
}

// Retrieve the current DDS configuration
DDSInfo DDSLibrary::getInfo() const {
	DDSInfo info { };
	getInfoFunction(&info);
	return info;
}

void DDSLibrary::setMaxThreads(int count) const {
	setMaxThreadsFunction(count);
}

// Calculate the double dummy table for a single deal
ddTableResults DDSLibrary::calculateTable(const ddTableDeal &deal) const {
	// Initialise the results structure
	ddTableResults results { };

	// Perform the double dummy calculation
	const int status = calcDDtableFunction(deal, &results);

	// Check for a DDS error
	if (status != RETURN_NO_FAULT) {
		throw std::runtime_error(
				"CalcDDtable failed with DDS error code "
						+ std::to_string(status));
	}
	return results;
}

// Calculate all denominations or a selected denomination
void DDSLibrary::calculateAllTables(
        ddTableDeals& batch,
        ddTablesRes& results,
        int onlyStrain) const
{
    if (onlyStrain < -1 || onlyStrain >= DDS_STRAINS)
        throw std::invalid_argument("Invalid DDS strain");

    constexpr int mode = -1;

    int trumpFilter[DDS_STRAINS]{};

    // DDS excludes denominations whose filter value is 1
    if (onlyStrain >= 0)
        for (int s = 0; s < DDS_STRAINS; ++s)
            trumpFilter[s] = (s != onlyStrain);

    // Par calculation is disabled, so no par results buffer is required.
    static_assert(mode == -1, "Par calculation requires an output buffer");
    const int status = calcAllTablesFunction(
            &batch, mode, trumpFilter, &results, nullptr);
    if (status != RETURN_NO_FAULT)
        throw std::runtime_error(
            "CalcAllTables failed with DDS error code "
            + std::to_string(status));
}
