#pragma clang system_header
#pragma once

// A library the checks never compile (a system header, which no rule verifies): its functions have no body to be seen.
namespace NA48
{
	struct CApp;
	struct CState;
	void fg_ForeignLibrary(CApp &_App);
	void fg_ForeignState(CState &_State);
	void fg_ForeignRead(CApp const &_App);
}
