# CMake build for the Linux/Docker path only. The Windows dev workflow stays on
# Kung-Fu-Chess.sln/MSBuild -- this is an additive build for Kung-Fu-Chess.Server and the
# core lib it needs, used to produce the container image. Kung-Fu-Chess.UI (OpenCV GUI)
# and Kung-Fu-Chess.Tests are not part of this build; they stay Windows-only for now.
cmake_minimum_required(VERSION 3.21)
# C is needed for the vendored sqlite3.c amalgamation.
project(KungFuChess CXX C)

# Matches the Windows build's stdcpp20 (.vcxproj) -- our own code uses std::erase_if
# (RealTimeArbiter.cpp), a real C++20 library feature, so this isn't optional. The
# vendored websocketpp headers needed a small patch for GCC's stricter C++20
# destructor/constructor-name grammar (see their edits) -- MSVC accepted the old,
# technically-ill-formed template-id form; GCC does not.
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_subdirectory(Kung-Fu-Chess)
add_subdirectory(Kung-Fu-Chess.Server)
add_subdirectory(Kung-Fu-Chess.Gateway)
add_subdirectory(Kung-Fu-Chess.Auth)
add_subdirectory(Kung-Fu-Chess.Matchmaker)
