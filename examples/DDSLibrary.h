/*
 * DDSLibrary.h
 *
 * Purpose:
 *   Provide a reusable interface to a dynamically loaded
 *   Double Dummy Solver (DDS) library.
 *
 *   Manage the lifetime of the DLL and provide access
 *   to its exported functions.
 *
 * Created: 24 December 2026
 * Author: Malcolm Corney
 */


#ifndef DDSLIBRARY_H_
#define DDSLIBRARY_H_

#include <windows.h>
#include "../include/dll.h"

class DDSLibrary
{
public:
	// Load the specified DDS library
	explicit DDSLibrary(const wchar_t* dllPath);

	// release the library when the object is destroyed
	~DDSLibrary();

	// prevent copying of the library handle
	DDSLibrary(const DDSLibrary&) = delete;
	DDSLibrary& operator=(const DDSLibrary&) = delete;

	// retrieve the current DDS configuration
	DDSInfo getInfo() const;

	// Set the maximum number of DDS worker threads
	void setMaxThreads(int count) const;

private:
	// Windows handle to the loaded library
	HMODULE library = nullptr;

	// Function pointer to the exported GetDDSInfo function
	decltype(&GetDDSInfo) getInfoFunction = nullptr;
	decltype(&SetMaxThreads) setMaxThreadsFunction = nullptr;
};

#endif /* DDSLIBRARY_H_ */
