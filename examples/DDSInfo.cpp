/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * DDSInfo.cpp
 * Purpose:
 *   Examine the configuration and threading capabilities
 *   of a compiled Double Dummy Solver (DDS) library.
 *
 *   Load the library dynamically to allow different DDS
 *   builds to be examined without recompiling this program.
 *
 * Created: 23 December 2026
 * Author: Malcolm Corney
 */

#include <exception>
#include <iostream>
#include <filesystem>

#include "DDSLibrary.h"

int main(int argc, char *argv[]) {

	// Specify the DDS library to examine
	const std::filesystem::path dllPath =
			argc > 1 ? argv[1] : "D:/git/DDS/lib/dds.dll";

	try {
		// Load the DLL
		const DDSLibrary dds(dllPath.c_str());

		// Retrieve the DDS configuraion
		const DDSInfo info = dds.getInfo();

		// Display the configuration
		std::wcout << L"Successfully loaded: " << dllPath << std::endl;
		std::wcout << info.systemString << std::endl;
		std::wcout << L"Threading code: " << info.threading << std::endl;
		std::wcout << L"Configured threads: " << info.noOfThreads << std::endl;

	} catch (const std::exception &error) {
		std::cerr << error.what() << std::endl;
		return 1;
	}
	return 0;
}
