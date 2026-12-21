

#define CT_LTBLUE1	0.367	0.261	0.722
#define CT_DKBLUE1	0.199	0.0		0.398

#define CT_LTCYAN	0		0.5		0.5
#define CT_DKCYAN	0		0.25	0.25

#define ITEM_TYPE_TEXT 0                  // simple text
#define ITEM_TYPE_BUTTON 1                // button, basically text with a border 
#define ITEM_TYPE_RADIOBUTTON 2           // toggle button, may be grouped 
#define ITEM_TYPE_CHECKBOX 3              // check box
#define ITEM_TYPE_EDITFIELD 4             // editable text, associated with a cvar
#define ITEM_TYPE_COMBO 5                 // drop down list
#define ITEM_TYPE_LISTBOX		6		  // scrollable list  
#define ITEM_TYPE_MODEL			7         // model
#define ITEM_TYPE_OWNERDRAW		8         // owner draw, name specs what it is
#define ITEM_TYPE_NUMERICFIELD	9         // editable text, associated with a cvar
#define ITEM_TYPE_SLIDER		10        // mouse speed, volume, etc.
#define ITEM_TYPE_YESNO			11        // yes no cvar setting
#define ITEM_TYPE_MULTI			12        // multiple list setting, enumerated
#define ITEM_TYPE_BIND			13		  // multiple list setting, enumerated
#define ITEM_TYPE_TEXTSCROLL	14		  // scrolls text
//[INTSLIDER]
#define ITEM_TYPE_INTSLIDER		15		  // mouse speed, volume, etc.
//[/INTSLIDER]
    
#define ITEM_ALIGN_LEFT 0                 // left alignment
#define ITEM_ALIGN_CENTER 1               // center alignment
#define ITEM_ALIGN_RIGHT 2                // right alignment

#define ITEM_TEXTSTYLE_NORMAL 0           // normal text
#define ITEM_TEXTSTYLE_BLINK 1            // fast blinking
#define ITEM_TEXTSTYLE_PULSE 2            // slow pulsing
#define ITEM_TEXTSTYLE_SHADOWED 3         // drop shadow ( need a color for this )
#define ITEM_TEXTSTYLE_OUTLINED 4         // drop shadow ( need a color for this )
#define ITEM_TEXTSTYLE_OUTLINESHADOWED 5  // drop shadow ( need a color for this )
#define ITEM_TEXTSTYLE_SHADOWEDMORE 6         // drop shadow ( need a color for this )
                          
#define WINDOW_BORDER_NONE 0              // no border
#define WINDOW_BORDER_FULL 1              // full border based on border color ( single pixel )
#define WINDOW_BORDER_HORZ 2              // horizontal borders only
#define WINDOW_BORDER_VERT 3              // vertical borders only 
#define WINDOW_BORDER_KCGRADIENT 4        // horizontal border using the gradient bars
  
#define WINDOW_STYLE_EMPTY 0              // no background
#define WINDOW_STYLE_FILLED 1             // filled with background color
#define WINDOW_STYLE_GRADIENT 2           // gradient bar based on background color 
#define WINDOW_STYLE_SHADER   3           // gradient bar based on background color 
#define WINDOW_STYLE_TEAMCOLOR 4          // team color
#define WINDOW_STYLE_CINEMATIC 5          // cinematic

#define MENU_TRUE 1                       // uh.. true
#define MENU_FALSE 0                      // and false

#define HUD_VERTICAL				0x00
#define HUD_HORIZONTAL				0x01

// list box element types
#define LISTBOX_TEXT  0x00
#define LISTBOX_IMAGE 0x01

// list feeders
//#define FEEDER_HEADS						0x00			// model heads
#define FEEDER_MAPS							0x01			// text maps based on game type
#define FEEDER_SERVERS						0x02			// servers
//#define FEEDER_CLANS						0x03			// clan names
#define FEEDER_ALLMAPS						0x04			// all maps available, in graphic format
#define FEEDER_REDTEAM_LIST					0x05			// red team members
#define FEEDER_BLUETEAM_LIST				0x06			// blue team members
#define FEEDER_PLAYER_LIST					0x07			// players
#define FEEDER_TEAM_LIST					0x08			// team members for team voting
#define FEEDER_MODS							0x09			// team members for team voting
#define FEEDER_DEMOS 						0x0a			// team members for team voting
#define FEEDER_SCOREBOARD					0x0b			// team members for team voting
#define FEEDER_Q3HEADS		 				0x0c			// model heads
#define FEEDER_SERVERSTATUS					0x0d			// server status
#define FEEDER_FINDPLAYER					0x0e			// find player
#define FEEDER_CINEMATICS					0x0f			// cinematics

#define FEEDER_FORCECFG						0x10			// force config list

#define FEEDER_SIEGE_TEAM1					0x11			// siege class list for team1
#define FEEDER_SIEGE_TEAM2					0x12			// siege class list for team2

#define FEEDER_PLAYER_SPECIES				0x13			// models/player/*
#define FEEDER_PLAYER_SKIN_HEAD				0x14			// head*.skin files in species folder
#define FEEDER_PLAYER_SKIN_TORSO			0x15			// torso*.skin files in species folder
#define FEEDER_PLAYER_SKIN_LEGS				0x16			// lower*.skin files in species folder
#define FEEDER_COLORCHOICES					0x17			// special hack to feed text/actions from playerchoice.txt in species folder

#define FEEDER_TEAM1_INFANTRY				0x18			// for siege team choice
#define FEEDER_TEAM1_VANGUARD				0x19			// for siege team choice
#define FEEDER_TEAM1_SUPPORT				0x1a			// for siege team choice
#define FEEDER_TEAM1_JEDI					0x1b			// for siege team choice
#define FEEDER_TEAM1_DEMO					0x1c			// for siege team choice
#define FEEDER_TEAM1_HEAVY					0x1d			// for siege team choice

#define FEEDER_TEAM2_INFANTRY				0x1e			// for siege team choice
#define FEEDER_TEAM2_VANGUARD				0x1f			// for siege team choice
#define FEEDER_TEAM2_SUPPORT				0x20			// for siege team choice
#define FEEDER_TEAM2_JEDI					0x21			// for siege team choice
#define FEEDER_TEAM2_DEMO					0x22			// for siege team choice
#define FEEDER_TEAM2_HEAVY					0x23			// for siege team choice

#define FEEDER_SIEGE_BASE_CLASS				0x24			// for siege team choice
#define FEEDER_SIEGE_CLASS_WEAPONS			0x25			// for siege team choice
#define FEEDER_SIEGE_CLASS_INVENTORY		0x26			// for siege team choice
#define FEEDER_SIEGE_CLASS_FORCE			0x27			// for siege team choice
#define FEEDER_LANGUAGES					0x28			// for language choice
#define FEEDER_MOVES						0x29			// moves for the data pad moves screen
#define FEEDER_MOVES_TITLES					0x2a			// move titles for the data pad moves screen
#define FEEDER_SABER_SINGLE_INFO			0x2b			// saber single
#define FEEDER_SABER_STAFF_INFO				0x2c			// saber staff
#define FEEDER_ALLBOTS						0x2d			// saber staff
// display flags
#define CG_SHOW_BLUE_TEAM_HAS_REDFLAG     0x00000001
#define CG_SHOW_RED_TEAM_HAS_BLUEFLAG     0x00000002
#define CG_SHOW_ANYTEAMGAME               0x00000004
#define CG_SHOW_HARVESTER                 0x00000008
#define CG_SHOW_ONEFLAG                   0x00000010
#define CG_SHOW_CTF                       0x00000020
#define CG_SHOW_OBELISK                   0x00000040
#define CG_SHOW_HEALTHCRITICAL            0x00000080
#define CG_SHOW_SINGLEPLAYER              0x00000100
#define CG_SHOW_TOURNAMENT                0x00000200
#define CG_SHOW_DURINGINCOMINGVOICE       0x00000400
#define CG_SHOW_IF_PLAYER_HAS_FLAG				0x00000800
#define CG_SHOW_LANPLAYONLY								0x00001000
#define CG_SHOW_MINED											0x00002000
#define CG_SHOW_HEALTHOK			            0x00004000
#define CG_SHOW_TEAMINFO			            0x00008000
#define CG_SHOW_NOTEAMINFO		            0x00010000
#define CG_SHOW_OTHERTEAMHASFLAG          0x00020000
#define CG_SHOW_YOURTEAMHASENEMYFLAG      0x00040000
#define CG_SHOW_ANYNONTEAMGAME            0x00080000
#define CG_SHOW_2DONLY										0x10000000


#define UI_SHOW_LEADER				            0x00000001
#define UI_SHOW_NOTLEADER			            0x00000002
#define UI_SHOW_FAVORITESERVERS						0x00000004
#define UI_SHOW_ANYNONTEAMGAME						0x00000008
#define UI_SHOW_ANYTEAMGAME								0x00000010
#define UI_SHOW_NEWHIGHSCORE							0x00000020
#define UI_SHOW_DEMOAVAILABLE							0x00000040
#define UI_SHOW_NEWBESTTIME								0x00000080
#define UI_SHOW_FFA												0x00000100
#define UI_SHOW_NOTFFA										0x00000200
#define UI_SHOW_NETANYNONTEAMGAME	 				0x00000400
#define UI_SHOW_NETANYTEAMGAME		 				0x00000800
#define UI_SHOW_NOTFAVORITESERVERS				0x00001000




// owner draw types
// ideally these should be done outside of this file but
// this makes it much easier for the macro expansion to 
// convert them for the designers ( from the .menu files )
#define CG_OWNERDRAW_BASE 1
#define CG_PLAYER_ARMOR_ICON 1              
#define CG_PLAYER_ARMOR_VALUE 2
#define CG_PLAYER_HEAD 3
#define CG_PLAYER_HEALTH 4
#define CG_PLAYER_AMMO_ICON 5
#define CG_PLAYER_AMMO_VALUE 6
#define CG_SELECTEDPLAYER_HEAD 7
#define CG_SELECTEDPLAYER_NAME 8
#define CG_SELECTEDPLAYER_LOCATION 9
#define CG_SELECTEDPLAYER_STATUS 10
#define CG_SELECTEDPLAYER_WEAPON 11
#define CG_SELECTEDPLAYER_POWERUP 12

#define CG_FLAGCARRIER_HEAD 13
#define CG_FLAGCARRIER_NAME 14
#define CG_FLAGCARRIER_LOCATION 15
#define CG_FLAGCARRIER_STATUS 16
#define CG_FLAGCARRIER_WEAPON 17
#define CG_FLAGCARRIER_POWERUP 18

#define CG_PLAYER_ITEM 19
#define CG_PLAYER_SCORE 20

#define CG_BLUE_FLAGHEAD 21
#define CG_BLUE_FLAGSTATUS 22
#define CG_BLUE_FLAGNAME 23
#define CG_RED_FLAGHEAD 24
#define CG_RED_FLAGSTATUS 25
#define CG_RED_FLAGNAME 26

#define CG_BLUE_SCORE 27
#define CG_RED_SCORE 28
#define CG_RED_NAME 29
#define CG_BLUE_NAME 30
#define CG_HARVESTER_SKULLS 31					// only shows in harvester
#define CG_ONEFLAG_STATUS 32						// only shows in one flag
#define CG_PLAYER_LOCATION 33
#define CG_TEAM_COLOR 34
#define CG_CTF_POWERUP 35
                                        
#define CG_AREA_POWERUP	36
#define CG_AREA_LAGOMETER	37            // painted with old system
#define CG_PLAYER_HASFLAG 38            
#define CG_GAME_TYPE 39                 // not done

#define CG_SELECTEDPLAYER_ARMOR 40      
#define CG_SELECTEDPLAYER_HEALTH 41
#define CG_PLAYER_STATUS 42
#define CG_FRAGGED_MSG 43               // painted with old system
#define CG_PROXMINED_MSG 44             // painted with old system
#define CG_AREA_FPSINFO 45              // painted with old system
#define CG_AREA_SYSTEMCHAT 46           // painted with old system
#define CG_AREA_TEAMCHAT 47             // painted with old system
#define CG_AREA_CHAT 48                 // painted with old system
#define CG_GAME_STATUS 49
#define CG_KILLER 50
#define CG_PLAYER_ARMOR_ICON2D 51              
#define CG_PLAYER_AMMO_ICON2D 52
#define CG_ACCURACY 53
#define CG_ASSISTS 54
#define CG_DEFEND 55
#define CG_EXCELLENT 56
#define CG_IMPRESSIVE 57
#define CG_PERFECT 58
#define CG_GAUNTLET 59
#define CG_SPECTATORS 60
#define CG_TEAMINFO 61
#define CG_VOICE_HEAD 62
#define CG_VOICE_NAME 63
#define CG_PLAYER_HASFLAG2D 64            
#define CG_HARVESTER_SKULLS2D 65					// only shows in harvester
#define CG_CAPFRAGLIMIT 66	 
#define CG_1STPLACE 67
#define CG_2NDPLACE 68
#define CG_CAPTURES 69
#define CG_PLAYER_FORCE_VALUE 70




#define UI_OWNERDRAW_BASE 200
#define UI_HANDICAP 200
#define UI_EFFECTS 201
#define UI_PLAYERMODEL 202
#define UI_CLANNAME 203
#define UI_CLANLOGO 204
#define UI_GAMETYPE 205
#define UI_MAPPREVIEW 206
#define UI_SKILL 207
#define UI_BLUETEAMNAME 208
#define UI_REDTEAMNAME 209
#define UI_BLUETEAM1 210
#define UI_BLUETEAM2 211
#define UI_BLUETEAM3 212
#define UI_BLUETEAM4 213
#define UI_BLUETEAM5 214
#define UI_REDTEAM1 215
#define UI_REDTEAM2 216
#define UI_REDTEAM3 217
#define UI_REDTEAM4 218
#define UI_REDTEAM5 219
#define UI_NETSOURCE 220
#define UI_NETMAPPREVIEW 221
#define UI_NETFILTER 222
#define UI_TIER 223
#define UI_OPPONENTMODEL 224
#define UI_TIERMAP1 225
#define UI_TIERMAP2 226
#define UI_TIERMAP3 227
#define UI_PLAYERLOGO 228
#define UI_OPPONENTLOGO 229
#define UI_PLAYERLOGO_METAL 230
#define UI_OPPONENTLOGO_METAL 231
#define UI_PLAYERLOGO_NAME 232
#define UI_OPPONENTLOGO_NAME 233
#define UI_TIER_MAPNAME 234
#define UI_TIER_GAMETYPE 235
#define UI_ALLMAPS_SELECTION 236
#define UI_OPPONENT_NAME 237
#define UI_VOTE_KICK 238
#define UI_BOTNAME 239
#define UI_BOTSKILL 240
#define UI_REDBLUE 241
#define UI_CROSSHAIR 242
#define UI_SELECTEDPLAYER 243
#define UI_MAPCINEMATIC 244
#define UI_NETGAMETYPE 245
#define UI_NETMAPCINEMATIC 246
#define UI_SERVERREFRESHDATE 247
#define UI_SERVERMOTD 248
#define UI_GLINFO  249
#define UI_KEYBINDSTATUS 250
#define UI_CLANCINEMATIC 251
#define UI_MAP_TIMETOBEAT 252
#define UI_JOINGAMETYPE 253
#define UI_PREVIEWCINEMATIC 254
#define UI_STARTMAPCINEMATIC 255
#define UI_MAPS_SELECTION 256
#define UI_FORCE_SIDE 257
#define UI_FORCE_RANK 258
#define UI_FORCE_RANK_HEAL 259
#define UI_FORCE_RANK_LEVITATION 260
#define UI_FORCE_RANK_SPEED 261
#define UI_FORCE_RANK_PUSH 262
#define UI_FORCE_RANK_PULL 263
#define UI_FORCE_RANK_TELEPATHY 264
#define UI_FORCE_RANK_GRIP 265
#define UI_FORCE_RANK_LIGHTNING 266
#define UI_FORCE_RANK_RAGE 267
#define UI_FORCE_RANK_PROTECT 268
#define UI_FORCE_RANK_ABSORB 269
#define UI_FORCE_RANK_TEAM_HEAL 270
#define UI_FORCE_RANK_TEAM_FORCE	271
#define UI_FORCE_RANK_DRAIN			272
#define UI_FORCE_RANK_SEE			273
#define UI_FORCE_RANK_SABERATTACK	274
#define UI_FORCE_RANK_SABERDEFEND	275
#define UI_FORCE_RANK_SABERTHROW	276
#define UI_VERSION					277
#define UI_TOTALFORCESTARS			278
#define UI_AUTOSWITCHLIST			279

//How handy it would be if this were an enum.
#define UI_BLUETEAM6 280
#define UI_BLUETEAM7 281
#define UI_BLUETEAM8 282
#define UI_REDTEAM6 283
#define UI_REDTEAM7 284
#define UI_REDTEAM8 285

// Yes it would be handy
#define UI_FORCE_MASTERY_SET 286
#define UI_SKIN_COLOR 287
#define UI_FORCE_POINTS 288

//extra, for patch
#define UI_JEDI_NONJEDI 289

#define UI_CHAT_MAIN		291
#define UI_CHAT_ATTACK		292
#define UI_CHAT_DEFEND		293
#define UI_CHAT_REQUEST		294
#define UI_CHAT_REPLY		295
#define UI_CHAT_SPOT		296
#define UI_CHAT_TACTICAL	297

//[ExpSys]
#define UI_FORCE_RANK_JETPACK		298		//Jetpack skill rank ownerDraw
#define UI_FORCE_RANK_PISTOL		299
#define UI_FORCE_RANK_BLASTER		300
#define UI_FORCE_RANK_THERMALS		301
#define UI_FORCE_RANK_ROCKETS		302
#define UI_FORCE_RANK_BACTA			303
#define UI_FORCE_RANK_FLAMETHROWER	304
#define UI_FORCE_RANK_BOWCASTER		305
#define UI_FORCE_RANK_FORCEFIELD	306
#define UI_FORCE_RANK_CLOAK			307
#define UI_FORCE_RANK_SEEKER		308
#define UI_FORCE_RANK_SENTRY		309
#define UI_FORCE_RANK_DETPACK		310
#define UI_FORCE_RANK_REPEATER      311    
#define UI_FORCE_RANK_DISRUPTOR     312
//[StanceSelection]
#define UI_FORCE_RANK_BLUESTYLE		313
#define UI_FORCE_RANK_REDSTYLE		314
#define UI_FORCE_RANK_PURPLESTYLE	315
#define UI_FORCE_RANK_GREENSTYLE	316
#define UI_FORCE_RANK_DUALSTYLE		317
#define UI_FORCE_RANK_STAFFSTYLE	318
#define UI_FORCE_RANK_FLECHETTE		319
#define UI_FORCE_RANK_TRIPMINE 320
#define UI_FORCE_RANK_DEMP2 321
#define UI_FORCE_RANK_CONCUSSION 322
#define UI_FORCE_RANK_OLD 323
#define UI_FORCE_RANK_EWEB 324
#define UI_FORCE_RANK_BINOCULARS 325
#define UI_FORCE_RANK_WRIST 326
#define UI_FORCE_RANK_HEALTH 327
#define UI_FORCE_RANK_SHIELDS 328
#define UI_FORCE_RANK_REPAIR 329
#define UI_FORCE_RANK_ELECTROSHOCKER 330
#define UI_FORCE_RANK_SPHERESHIELD 331
#define UI_FORCE_RANK_OVERLOAD 332
#define UI_FORCE_RANK_SQUADTEAM 333
#define UI_FORCE_RANK_SQUADTEAMA 334
#define UI_FORCE_RANK_SQUADTEAMB 335
#define UI_FORCE_RANK_SQUADTEAMC 336 
#define UI_FORCE_RANK_VEHICLEMOUNT 337
#define UI_FORCE_RANK_LIGHTVEHICLEA 338
#define UI_FORCE_RANK_MEDIUMVEHICLEA 339
#define UI_FORCE_RANK_HEAVYVEHICLEA 340
#define UI_FORCE_RANK_FIGHTERSHIPA 341
#define UI_FORCE_RANK_BOMBERSHIPA 342
#define UI_FORCE_RANK_TRANSPORTSHIPA 343
#define UI_FORCE_RANK_LIGHTVEHICLEB 344
#define UI_FORCE_RANK_MEDIUMVEHICLEB 345
#define UI_FORCE_RANK_HEAVYVEHICLEB 346
#define UI_FORCE_RANK_FIGHTERSHIPB 347
#define UI_FORCE_RANK_BOMBERSHIPB 348
#define UI_FORCE_RANK_TRANSPORTSHIPB 349
#define UI_FORCE_RANK_GRAPPLE 350
#define UI_FORCE_RANK_AGILITY 351
#define UI_FORCE_RANK_STRENGTH 352
#define UI_FORCE_RANK_BACKPACKROCKET 353
#define UI_FORCE_RANK_BACKPACKROCKETA 354
#define UI_FORCE_RANK_SPECIALCHARACTERA 355
#define UI_FORCE_RANK_SPECIALCHARACTER 905
#define UI_FORCE_RANK_SPECIALCHARACTERB 906
#define UI_FORCE_RANK_JETPACKA 356
#define UI_FORCE_RANK_JETPACKB 357
#define UI_FORCE_RANK_JETPACKC 358
#define UI_FORCE_RANK_JETPACKD 902
#define UI_FORCE_RANK_JETPACKE 903
#define UI_FORCE_RANK_JETPACKF 904
#define UI_FORCE_RANK_PISTOLA 359
#define UI_FORCE_RANK_PISTOLB 360
#define UI_FORCE_RANK_BLASTERA 361
#define UI_FORCE_RANK_BLASTERB 362
#define UI_FORCE_RANK_DISRUPTORA 363
#define UI_FORCE_RANK_DISRUPTORB 364
#define UI_FORCE_RANK_BOWCASTERA 365
#define UI_FORCE_RANK_BOWCASTERB 366
#define UI_FORCE_RANK_REPEATERA 367
#define UI_FORCE_RANK_REPEATERB 368
#define UI_FORCE_RANK_DEMP2A 369
#define UI_FORCE_RANK_DEMP2B 370
#define UI_FORCE_RANK_FLECHETTEA 371
#define UI_FORCE_RANK_FLECHETTEB 372
#define UI_FORCE_RANK_CONCUSSIONA 373
#define UI_FORCE_RANK_CONCUSSIONB 374
#define UI_FORCE_RANK_ROCKETSA 375
#define UI_FORCE_RANK_ROCKETSB 376
#define UI_FORCE_RANK_THERMALSA 377
#define UI_FORCE_RANK_THERMALSB 378
#define UI_FORCE_RANK_TRIPMINEA 379
#define UI_FORCE_RANK_TRIPMINEB 380
#define UI_FORCE_RANK_DETPACKA 381
#define UI_FORCE_RANK_DETPACKB 382
#define UI_FORCE_RANK_OLDA 383
#define UI_FORCE_RANK_OLDB 384	
#define UI_FORCE_RANK_FLAMETHROWERA 385	
#define UI_FORCE_RANK_ELECTROSHOCKERA 386	
#define UI_FORCE_RANK_LIGHTNINGA 387	
#define UI_FORCE_RANK_DRAINA 388	
#define UI_FORCE_RANK_GRIPA 389	
#define UI_FORCE_RANK_ABSORBA 390	
#define UI_FORCE_RANK_PROTECTA 391	
#define UI_FORCE_RANK_DESTRUCTIONA 392
#define UI_FORCE_RANK_HEALA 393
#define UI_FORCE_RANK_RAGEA 394
#define UI_FORCE_RANK_TELEPATHYA 395
#define UI_FORCE_RANK_STASISA 396
#define UI_FORCE_RANK_PUSHA 397
#define UI_FORCE_RANK_PULLA 398
#define UI_FORCE_RANK_POWER 399
#define UI_FORCE_RANK_RESISTANCE 400
#define UI_PLAYERNAME 401
#define UI_BLUETEAM9 402
#define UI_BLUETEAM10 403
#define UI_BLUETEAM11 404
#define UI_REDTEAM9 405
#define UI_REDTEAM10 406
#define UI_REDTEAM11 407
#define UI_BLUETEAM12 408
#define UI_BLUETEAM13 409
#define UI_BLUETEAM14 410
#define UI_REDTEAM12 411
#define UI_REDTEAM13 412
#define UI_REDTEAM14 413
#define UI_BLUETEAM15 414
#define UI_BLUETEAM16 415
#define UI_REDTEAM15 416
#define UI_REDTEAM16 417

// V31 64-client bot roster ownerdraw IDs
#define UI_BLUETEAM17 418
#define UI_BLUETEAM18 419
#define UI_BLUETEAM19 420
#define UI_BLUETEAM20 421
#define UI_BLUETEAM21 422
#define UI_BLUETEAM22 423
#define UI_BLUETEAM23 424
#define UI_BLUETEAM24 425
#define UI_BLUETEAM25 426
#define UI_BLUETEAM26 427
#define UI_BLUETEAM27 428
#define UI_BLUETEAM28 429
#define UI_BLUETEAM29 430
#define UI_BLUETEAM30 431
#define UI_BLUETEAM31 432
#define UI_BLUETEAM32 433
#define UI_REDTEAM17 434
#define UI_REDTEAM18 435
#define UI_REDTEAM19 436
#define UI_REDTEAM20 437
#define UI_REDTEAM21 438
#define UI_REDTEAM22 439
#define UI_REDTEAM23 440
#define UI_REDTEAM24 441
#define UI_REDTEAM25 442
#define UI_REDTEAM26 443
#define UI_REDTEAM27 444
#define UI_REDTEAM28 445
#define UI_REDTEAM29 446
#define UI_REDTEAM30 447
#define UI_REDTEAM31 448
#define UI_REDTEAM32 449

/* Upper half of each 64-slot team roster. */
#define UI_BLUETEAM33 1000
#define UI_BLUETEAM34 1001
#define UI_BLUETEAM35 1002
#define UI_BLUETEAM36 1003
#define UI_BLUETEAM37 1004
#define UI_BLUETEAM38 1005
#define UI_BLUETEAM39 1006
#define UI_BLUETEAM40 1007
#define UI_BLUETEAM41 1008
#define UI_BLUETEAM42 1009
#define UI_BLUETEAM43 1010
#define UI_BLUETEAM44 1011
#define UI_BLUETEAM45 1012
#define UI_BLUETEAM46 1013
#define UI_BLUETEAM47 1014
#define UI_BLUETEAM48 1015
#define UI_BLUETEAM49 1016
#define UI_BLUETEAM50 1017
#define UI_BLUETEAM51 1018
#define UI_BLUETEAM52 1019
#define UI_BLUETEAM53 1020
#define UI_BLUETEAM54 1021
#define UI_BLUETEAM55 1022
#define UI_BLUETEAM56 1023
#define UI_BLUETEAM57 1024
#define UI_BLUETEAM58 1025
#define UI_BLUETEAM59 1026
#define UI_BLUETEAM60 1027
#define UI_BLUETEAM61 1028
#define UI_BLUETEAM62 1029
#define UI_BLUETEAM63 1030
#define UI_BLUETEAM64 1031
#define UI_REDTEAM33 1032
#define UI_REDTEAM34 1033
#define UI_REDTEAM35 1034
#define UI_REDTEAM36 1035
#define UI_REDTEAM37 1036
#define UI_REDTEAM38 1037
#define UI_REDTEAM39 1038
#define UI_REDTEAM40 1039
#define UI_REDTEAM41 1040
#define UI_REDTEAM42 1041
#define UI_REDTEAM43 1042
#define UI_REDTEAM44 1043
#define UI_REDTEAM45 1044
#define UI_REDTEAM46 1045
#define UI_REDTEAM47 1046
#define UI_REDTEAM48 1047
#define UI_REDTEAM49 1048
#define UI_REDTEAM50 1049
#define UI_REDTEAM51 1050
#define UI_REDTEAM52 1051
#define UI_REDTEAM53 1052
#define UI_REDTEAM54 1053
#define UI_REDTEAM55 1054
#define UI_REDTEAM56 1055
#define UI_REDTEAM57 1056
#define UI_REDTEAM58 1057
#define UI_REDTEAM59 1058
#define UI_REDTEAM60 1059
#define UI_REDTEAM61 1060
#define UI_REDTEAM62 1061
#define UI_REDTEAM63 1062
#define UI_REDTEAM64 1063
// End V31 64-client bot roster ownerdraw IDs

// Faction vehicle skills C-F (A/B retain their original ownerdraw IDs).
#define UI_FORCE_RANK_LIGHTVEHICLEC 450
#define UI_FORCE_RANK_MEDIUMVEHICLEC 451
#define UI_FORCE_RANK_HEAVYVEHICLEC 452
#define UI_FORCE_RANK_FIGHTERSHIPC 453
#define UI_FORCE_RANK_BOMBERSHIPC 454
#define UI_FORCE_RANK_TRANSPORTSHIPC 455
#define UI_FORCE_RANK_LIGHTVEHICLED 456
#define UI_FORCE_RANK_MEDIUMVEHICLED 457
#define UI_FORCE_RANK_HEAVYVEHICLED 458
#define UI_FORCE_RANK_FIGHTERSHIPD 459
#define UI_FORCE_RANK_BOMBERSHIPD 460
#define UI_FORCE_RANK_TRANSPORTSHIPD 461
#define UI_FORCE_RANK_LIGHTVEHICLEE 462
#define UI_FORCE_RANK_MEDIUMVEHICLEE 463
#define UI_FORCE_RANK_HEAVYVEHICLEE 464
#define UI_FORCE_RANK_FIGHTERSHIPE 465
#define UI_FORCE_RANK_BOMBERSHIPE 466
#define UI_FORCE_RANK_TRANSPORTSHIPE 467
#define UI_FORCE_RANK_LIGHTVEHICLEF 468
#define UI_FORCE_RANK_MEDIUMVEHICLEF 469
#define UI_FORCE_RANK_HEAVYVEHICLEF 470
#define UI_FORCE_RANK_FIGHTERSHIPF 471
#define UI_FORCE_RANK_BOMBERSHIPF 472
#define UI_FORCE_RANK_TRANSPORTSHIPF 473

// Squad-team faction selector skills D-L (A-C retain their original ownerdraw IDs).
#define UI_FORCE_RANK_SQUADTEAMD 474
#define UI_FORCE_RANK_SQUADTEAME 475
#define UI_FORCE_RANK_SQUADTEAMF 476
#define UI_FORCE_RANK_SQUADTEAMG 477
#define UI_FORCE_RANK_SQUADTEAMH 478
#define UI_FORCE_RANK_SQUADTEAMI 479
#define UI_FORCE_RANK_SQUADTEAMJ 480
#define UI_FORCE_RANK_SQUADTEAMK 481
#define UI_FORCE_RANK_SQUADTEAML 482
#define UI_FORCE_RANK_RADAR 483
//[/StanceSelection]
//[/ExpSys]

#define VOICECHAT_GETFLAG			"getflag"				// command someone to get the flag
#define VOICECHAT_OFFENSE			"offense"				// command someone to go on offense
#define VOICECHAT_DEFEND			"defend"				// command someone to go on defense
#define VOICECHAT_DEFENDFLAG		"defendflag"			// command someone to defend the flag
#define VOICECHAT_PATROL			"patrol"				// command someone to go on patrol (roam)
#define VOICECHAT_CAMP				"camp"					// command someone to camp (we don't have sounds for this one)
#define VOICECHAT_FOLLOWME			"followme"				// command someone to follow you
#define VOICECHAT_RETURNFLAG		"returnflag"			// command someone to return our flag
#define VOICECHAT_FOLLOWFLAGCARRIER	"followflagcarrier"		// command someone to follow the flag carrier
#define VOICECHAT_YES				"yes"					// yes, affirmative, etc.
#define VOICECHAT_NO				"no"					// no, negative, etc.
#define VOICECHAT_ONGETFLAG			"ongetflag"				// I'm getting the flag
#define VOICECHAT_ONOFFENSE			"onoffense"				// I'm on offense
#define VOICECHAT_ONDEFENSE			"ondefense"				// I'm on defense
#define VOICECHAT_ONPATROL			"onpatrol"				// I'm on patrol (roaming)
#define VOICECHAT_ONCAMPING			"oncamp"				// I'm camping somewhere
#define VOICECHAT_ONFOLLOW			"onfollow"				// I'm following
#define VOICECHAT_ONFOLLOWCARRIER	"onfollowcarrier"		// I'm following the flag carrier
#define VOICECHAT_ONRETURNFLAG		"onreturnflag"			// I'm returning our flag
#define VOICECHAT_INPOSITION		"inposition"			// I'm in position
#define VOICECHAT_IHAVEFLAG			"ihaveflag"				// I have the flag
#define VOICECHAT_BASEATTACK		"baseattack"			// the base is under attack
#define VOICECHAT_ENEMYHASFLAG		"enemyhasflag"			// the enemy has our flag (CTF)
#define VOICECHAT_STARTLEADER		"startleader"			// I'm the leader
#define VOICECHAT_STOPLEADER		"stopleader"			// I resign leadership
#define VOICECHAT_TRASH				"trash"					// lots of trash talk
#define VOICECHAT_WHOISLEADER		"whoisleader"			// who is the team leader
#define VOICECHAT_WANTONDEFENSE		"wantondefense"			// I want to be on defense
#define VOICECHAT_WANTONOFFENSE		"wantonoffense"			// I want to be on offense
#define VOICECHAT_KILLINSULT		"kill_insult"			// I just killed you
#define VOICECHAT_TAUNT				"taunt"					// I want to taunt you
#define VOICECHAT_DEATHINSULT		"death_insult"			// you just killed me
#define VOICECHAT_KILLGAUNTLET		"kill_gauntlet"			// I just killed you with the gauntlet
#define VOICECHAT_PRAISE			"praise"				// you did something good

// Campaign objective panel, separate from the multiplayer scoreboard.
#define UI_CAMPAIGN_OBJECTIVES 907

// Data-driven pregame army selector.
#define UI_ARMIES 1064
