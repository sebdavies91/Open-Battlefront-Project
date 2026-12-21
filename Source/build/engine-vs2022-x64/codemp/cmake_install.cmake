# Install script for directory: E:/Program Files (x86)/LucasArts/Star Wars Jedi Knight Jedi Academy Code and Server/GameData/Source/codemp

# Set the install prefix
if(NOT DEFINED CMAKE_INSTALL_PREFIX)
  set(CMAKE_INSTALL_PREFIX "C:/Program Files/Open Battlefront Project")
endif()
string(REGEX REPLACE "/$" "" CMAKE_INSTALL_PREFIX "${CMAKE_INSTALL_PREFIX}")

# Set the install configuration name.
if(NOT DEFINED CMAKE_INSTALL_CONFIG_NAME)
  if(BUILD_TYPE)
    string(REGEX REPLACE "^[^A-Za-z0-9_]+" ""
           CMAKE_INSTALL_CONFIG_NAME "${BUILD_TYPE}")
  else()
    set(CMAKE_INSTALL_CONFIG_NAME "Release")
  endif()
  message(STATUS "Install configuration: \"${CMAKE_INSTALL_CONFIG_NAME}\"")
endif()

# Set the component getting installed.
if(NOT CMAKE_INSTALL_COMPONENT)
  if(COMPONENT)
    message(STATUS "Install component: \"${COMPONENT}\"")
    set(CMAKE_INSTALL_COMPONENT "${COMPONENT}")
  else()
    set(CMAKE_INSTALL_COMPONENT)
  endif()
endif()

# Is this installation the result of a crosscompile?
if(NOT DEFINED CMAKE_CROSSCOMPILING)
  set(CMAKE_CROSSCOMPILING "FALSE")
endif()

if(NOT CMAKE_INSTALL_LOCAL_ONLY)
  # Include the install script for the subdirectory.
  include("E:/Program Files (x86)/LucasArts/Star Wars Jedi Knight Jedi Academy Code and Server/GameData/Source/build/engine-vs2022-x64/obp-game/cmake_install.cmake")
endif()

if(NOT CMAKE_INSTALL_LOCAL_ONLY)
  # Include the install script for the subdirectory.
  include("E:/Program Files (x86)/LucasArts/Star Wars Jedi Knight Jedi Academy Code and Server/GameData/Source/build/engine-vs2022-x64/obp-cgame/cmake_install.cmake")
endif()

if(NOT CMAKE_INSTALL_LOCAL_ONLY)
  # Include the install script for the subdirectory.
  include("E:/Program Files (x86)/LucasArts/Star Wars Jedi Knight Jedi Academy Code and Server/GameData/Source/build/engine-vs2022-x64/obp-ui/cmake_install.cmake")
endif()

if(NOT CMAKE_INSTALL_LOCAL_ONLY)
  # Include the install script for the subdirectory.
  include("E:/Program Files (x86)/LucasArts/Star Wars Jedi Knight Jedi Academy Code and Server/GameData/Source/build/engine-vs2022-x64/codemp/rd-vanilla/cmake_install.cmake")
endif()

if(NOT CMAKE_INSTALL_LOCAL_ONLY)
  # Include the install script for the subdirectory.
  include("E:/Program Files (x86)/LucasArts/Star Wars Jedi Knight Jedi Academy Code and Server/GameData/Source/build/engine-vs2022-x64/codemp/rd-rend2/cmake_install.cmake")
endif()

if(CMAKE_INSTALL_COMPONENT STREQUAL "JKAMPClient" OR NOT CMAKE_INSTALL_COMPONENT)
  if(CMAKE_INSTALL_CONFIG_NAME MATCHES "^([Dd][Ee][Bb][Uu][Gg])$")
    file(INSTALL DESTINATION "${CMAKE_INSTALL_PREFIX}/JediAcademy" TYPE EXECUTABLE FILES "E:/Program Files (x86)/LucasArts/Star Wars Jedi Knight Jedi Academy Code and Server/GameData/openbattlefrontproject.exe")
  elseif(CMAKE_INSTALL_CONFIG_NAME MATCHES "^([Rr][Ee][Ll][Ee][Aa][Ss][Ee])$")
    file(INSTALL DESTINATION "${CMAKE_INSTALL_PREFIX}/JediAcademy" TYPE EXECUTABLE FILES "E:/Program Files (x86)/LucasArts/Star Wars Jedi Knight Jedi Academy Code and Server/GameData/openbattlefrontproject.exe")
  elseif(CMAKE_INSTALL_CONFIG_NAME MATCHES "^([Mm][Ii][Nn][Ss][Ii][Zz][Ee][Rr][Ee][Ll])$")
    file(INSTALL DESTINATION "${CMAKE_INSTALL_PREFIX}/JediAcademy" TYPE EXECUTABLE FILES "E:/Program Files (x86)/LucasArts/Star Wars Jedi Knight Jedi Academy Code and Server/GameData/openbattlefrontproject.exe")
  elseif(CMAKE_INSTALL_CONFIG_NAME MATCHES "^([Rr][Ee][Ll][Ww][Ii][Tt][Hh][Dd][Ee][Bb][Ii][Nn][Ff][Oo])$")
    file(INSTALL DESTINATION "${CMAKE_INSTALL_PREFIX}/JediAcademy" TYPE EXECUTABLE FILES "E:/Program Files (x86)/LucasArts/Star Wars Jedi Knight Jedi Academy Code and Server/GameData/openbattlefrontproject.exe")
  endif()
endif()

if(CMAKE_INSTALL_COMPONENT STREQUAL "JKAMPClient" OR NOT CMAKE_INSTALL_COMPONENT)
  file(INSTALL DESTINATION "${CMAKE_INSTALL_PREFIX}/JediAcademy" TYPE FILE FILES "E:/Program Files (x86)/LucasArts/Star Wars Jedi Knight Jedi Academy Code and Server/GameData/Source/lib/SDL2/bin/x64/SDL2.dll")
endif()

if(CMAKE_INSTALL_COMPONENT STREQUAL "JKAMPServer" OR NOT CMAKE_INSTALL_COMPONENT)
  if(CMAKE_INSTALL_CONFIG_NAME MATCHES "^([Dd][Ee][Bb][Uu][Gg])$")
    file(INSTALL DESTINATION "${CMAKE_INSTALL_PREFIX}/JediAcademy" TYPE EXECUTABLE FILES "E:/Program Files (x86)/LucasArts/Star Wars Jedi Knight Jedi Academy Code and Server/GameData/openbattlefrontprojectded.exe")
  elseif(CMAKE_INSTALL_CONFIG_NAME MATCHES "^([Rr][Ee][Ll][Ee][Aa][Ss][Ee])$")
    file(INSTALL DESTINATION "${CMAKE_INSTALL_PREFIX}/JediAcademy" TYPE EXECUTABLE FILES "E:/Program Files (x86)/LucasArts/Star Wars Jedi Knight Jedi Academy Code and Server/GameData/openbattlefrontprojectded.exe")
  elseif(CMAKE_INSTALL_CONFIG_NAME MATCHES "^([Mm][Ii][Nn][Ss][Ii][Zz][Ee][Rr][Ee][Ll])$")
    file(INSTALL DESTINATION "${CMAKE_INSTALL_PREFIX}/JediAcademy" TYPE EXECUTABLE FILES "E:/Program Files (x86)/LucasArts/Star Wars Jedi Knight Jedi Academy Code and Server/GameData/openbattlefrontprojectded.exe")
  elseif(CMAKE_INSTALL_CONFIG_NAME MATCHES "^([Rr][Ee][Ll][Ww][Ii][Tt][Hh][Dd][Ee][Bb][Ii][Nn][Ff][Oo])$")
    file(INSTALL DESTINATION "${CMAKE_INSTALL_PREFIX}/JediAcademy" TYPE EXECUTABLE FILES "E:/Program Files (x86)/LucasArts/Star Wars Jedi Knight Jedi Academy Code and Server/GameData/openbattlefrontprojectded.exe")
  endif()
endif()

string(REPLACE ";" "\n" CMAKE_INSTALL_MANIFEST_CONTENT
       "${CMAKE_INSTALL_MANIFEST_FILES}")
if(CMAKE_INSTALL_LOCAL_ONLY)
  file(WRITE "E:/Program Files (x86)/LucasArts/Star Wars Jedi Knight Jedi Academy Code and Server/GameData/Source/build/engine-vs2022-x64/codemp/install_local_manifest.txt"
     "${CMAKE_INSTALL_MANIFEST_CONTENT}")
endif()
