============================================================================================================================================
SW OPEN BATTLEFRONT PROJECT EXPANDED README
============================================================================================================================================

============================================================================================================================================
DOCUMENT INFORMATION
============================================================================================================================================

Project: SW Open Battlefront Project
Edition: Expanded
Document: ReadMe
File Name: SWOBP_Expanded_Readme.txt
Author: Mandalore1st & OJP Team
Legacy SW OJP Enhanced Universe Expanded Release Date: 23-01-2021
SW Open Battlefront Project Expanded Release Date: 28-07-2026
SW Open Battlefront Project Expanded Update Date: 23-12-2026
Filesize: To be confirmed in final upload

============================================================================================================================================
GENERAL DESCRIPTION
============================================================================================================================================

This document provides installation, first-run, later-run, configuration, related-documentation, credits-reference and legal information for the Expanded release of SW Open Battlefront Project.

============================================================================================================================================
INSTALLATION INSTRUCTIONS
============================================================================================================================================

A) REQUIREMENTS
---------------

A legitimate installation of Star Wars Jedi Knight: Jedi Academy (Windows, 64-bit operating system).
For Jedi Outcast campaign content, retain the original Jedi Outcast assets required by the supplied campaign support, including original mission/dialogue text, textures and cinematics where applicable.
Use only the original game resources from your own installations, as instructed by the supplied campaign support tools.

B) INSTALLATION
---------------

1) A clean installation is recommended.
2) Extract the supplied Expanded archive and copy its folders, libraries and executables into Jedi Academy/GameData, preserving the original directory layout. Do not copy the GameData folder inside another GameData folder.
3) Retain the original Jedi Academy base files. The new native game executable and dedicated server are located directly in GameData, alongside SDL2.dll and the supplied x64 renderer libraries.
4) The openbattlefrontproject folder contains the shared Assets package, matching OBP_UI.pk3, OBPE_Bots.pk3 and OBPE_Maps.pk3 data, the matching x64 gameplay modules, configuration files and server launchers. Preserve the supplied package names. Install the additional Expanded skin and map packages supplied with this edition.
5) Select ONE edition only. Do not mix the Standard and Expanded bot/map packages in the same mod installation or stack earlier asset/UI overlays over the new version.
6) For the original Outcast campaign presentation, install the required resources from your owned Outcast game if not already present. The source distribution provides IMPORT_OUTCAST_SUPPORT.cmd and INSTALL_CAMPAIGN_VIDEOS.cmd for optional installation of the relevant original resources. The video installer is only necessary if the required original RoQ files are not installed.

============================================================================================================================================
BEFORE PLAYING
============================================================================================================================================

Do not use the old 32-bit Engine PK3 or mismatched 32-bit or older native gameplay modules with the native executables.
Start with the supplied OBPConfig.cfg and OBPServer.cfg; do not overwrite them with a previous configuration.
Previous campaign saves may be incompatible with the new native save format. Keep backups and start a new campaign when upgrading.

============================================================================================================================================
HOW TO RUN
============================================================================================================================================

A) FIRST RUN AND LATER RUNS
---------------------------

Double click openbattlefrontproject.exe from Jedi Academy/GameData. The native executable uses the openbattlefrontproject mod directory by default.
Alternatively create a shortcut to openbattlefrontproject.exe with the GameData folder as its working directory and +set fs_game openbattlefrontproject as an argument.
The supplied configuration selects rd-vanilla by default. The other included renderer is rd-rend2; it can be selected using the corresponding native renderer configuration.

B) PLAY
-------

Singleplayer: select Play -> Singleplayer -> New Game. Campaign mission, save and checkpoint options are available through the new menus. Restart Mission resets the mission; Load Last Checkpoint restores the checkpoint state.
Multiplayer: select Play -> Multiplayer -> Solo, Create, Join or Demo. Cooperative is a multiplayer game type; it is separate from Singleplayer. Use the bot and army selection menus to populate the chosen battle.

C) DEDICATED SERVER
-------------------

For local dedicated play, use StartOBPServer.bat in GameData/openbattlefrontproject, then ConnectOBPServer.bat in the same folder.
The dedicated executable openbattlefrontprojectded.exe reads OBPServer.cfg automatically. The supplied default local binding is localhost:29071, with sv_maxclients 128. Edit OBPServer.cfg rather than the client configuration for dedicated-server settings.
For hosting beyond your own computer, configure the network, access and server credentials deliberately; change the supplied RCON password placeholder before enabling remote administration. Match the client connection address/port to your own configuration. Do not assume compatibility with a previous update, clients or servers.

============================================================================================================================================
WHILE PLAYING
============================================================================================================================================

The supplied OBPConfig.cfg sets rate 512000. The old /rate 90000 instruction is no longer the default. Adjust client/server rates to your connection and server configuration requirements.
The engine supports substantially larger battles; the maximum practical size and visual performance depend on your hardware, maps, bots, NPCs and effects. Reduce the battle size or graphics settings if necessary.
Use matching builds and content packages when joining multiplayer games. Standard and Expanded have the same gameplay update but different available skins, bot rosters and maps.

============================================================================================================================================
RELATED DOCUMENTATION
============================================================================================================================================

SWOBP_Expanded_Contents.txt - gameplay and content inventory.
SWOBP_Expanded_Credits.txt - original asset credits, contributions and relevant licences.
SWOBP_Updates.txt - complete history.

============================================================================================================================================
COMMUNITY ACKNOWLEDGEMENTS
============================================================================================================================================

THANK YOU VERY MUCH TO THE CURRENT AND OLD MEMBERS OF THE JK COMMUNITY, OJP, KOTF, MB2, OpenJK, AND JKG TEAMS.
WITHOUT YOU, STAR WARS OPEN BATTLEFRONT PROJECT WOULD NOT BE A REALITY.
ALL OF YOU CAN CONSIDER YOURSELVES TO BE COAUTHORS OF STAR WARS OPEN BATTLEFRONT PROJECT.

============================================================================================================================================
LEGAL NOTICE
============================================================================================================================================

THIS MODIFICATION IS NOT MADE, DISTRIBUTED, OR SUPPORTED BY ACTIVISION, RAVEN, OR LUCASARTS ENTERTAINMENT COMPANY LLC. ELEMENTS TM & © LUCASARTS ENTERTAINMENT COMPANY LLC AND/OR ITS LICENSORS.
