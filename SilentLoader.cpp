#include <windows.h>
#include <tlhelp32.h> // Header for process snapshot functions
#include <string.h>  // Header for _stricmp (compare strings case-insensitively)
#include <stdlib.h>  // Header for wcstombs_s (function to convert wide char to multi-byte char)

// --- Find PID by Application's name ---
DWORD GetProcessIdByName(const char* processName)
{
	PROCESSENTRY32 entry; // Structure to hold process information
	entry.dwSize = sizeof(PROCESSENTRY32); // Initialize the size of the structure

	HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0); // Take a snapshot of all processes in the system

	if (snapshot == INVALID_HANDLE_VALUE) { // Check for valid snapshot
		return 0;
	}

	if (Process32First(snapshot, &entry) == TRUE) // Get the first process from the snapshot
	{
		while (Process32Next(snapshot, &entry) == TRUE) // Iterate through all processes
		{
			char exeFileAnsi[MAX_PATH]; // Buffer to hold the ANSI version of the executable file name
			size_t charsConverted = 0; // Variable to hold the number of characters converted

			// Safely convert from Unicode (wchar_t*) to ANSI (char*)
			wcstombs_s(
				&charsConverted, // Number of characters converted
				exeFileAnsi, // Destination buffer
				MAX_PATH, // Size of destination buffer
				entry.szExeFile, // Source wide-character string, this is the executable name
				MAX_PATH // Maximum number of bytes to convert
			);

			if (_stricmp(exeFileAnsi, processName) == 0)
			{
				CloseHandle(snapshot);
				return entry.th32ProcessID; // Found!
			}
		}
	}

	CloseHandle(snapshot); // Close the snapshot handle
	return 0;
}

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance,
	LPSTR lpCmdLine, int nCmdShow) // Use WinMain for silent execution (without GUI)
{
	const char* dllPath = "D:\\VTC\\Windows RE\\InjectDLLTest\\MyTestDLL\\Release\\MyTestDLL.dll";
	const char* gameExeName = "WINMINE.EXE";
	// -----------------

	DWORD pid = 0; // Game's PID
	HANDLE hProcess = NULL; // Handle to the game process

	while (true) // Infinite loop for running DLL background until exitting game
	{
		pid = GetProcessIdByName(gameExeName); // Get PID of game
		if (pid != 0) // If found the game process
		{
			hProcess = OpenProcess( // Open the game process with necessary access rights
				PROCESS_CREATE_THREAD | PROCESS_QUERY_INFORMATION |
				PROCESS_VM_OPERATION | PROCESS_VM_WRITE | PROCESS_VM_READ,
				FALSE, // Do not inherit handle
				pid
			);

			if (hProcess != NULL) // If successfully opened the process
			{
				LPVOID remoteMemory = VirtualAllocEx(hProcess, NULL, strlen(dllPath) + 1, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE); // Allocate memory in the remote process 

				if (remoteMemory != NULL) // If memory allocation succeeded
				{
					WriteProcessMemory(hProcess, remoteMemory, dllPath, strlen(dllPath) + 1, NULL); // Write the DLL path into the allocated memory

					LPVOID loadLibraryAddr = (LPVOID)GetProcAddress(GetModuleHandleA("kernel32.dll"), "LoadLibraryA"); // Get the address of LoadLibraryA function

					HANDLE hRemoteThread = CreateRemoteThread(hProcess, NULL, 0, (LPTHREAD_START_ROUTINE)loadLibraryAddr, remoteMemory, 0, NULL); // Create a remote thread in the game process to load the DLL

					if (hRemoteThread != NULL) // If remote thread creation succeeded
					{
						WaitForSingleObject(hRemoteThread, INFINITE); // Wait for the remote thread to finish
						CloseHandle(hRemoteThread); // Close the handle to the remote thread
						VirtualFreeEx(hProcess, remoteMemory, 0, MEM_RELEASE); // Free the allocated memory in the remote process
					}
				}

				CloseHandle(hProcess); // Close the handle to the game process
				break;
			}
		}

		Sleep(3000); // If not found, wait for 3 seconds before trying again
	}

	return 0; // Exit Loader
}

