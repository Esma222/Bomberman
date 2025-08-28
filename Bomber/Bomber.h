//-----------------------------------------------------------------
// Game Skeleton Application
// C++ Header - Skeleton.h
//-----------------------------------------------------------------

#pragma once

//-----------------------------------------------------------------
// Include Files
//-----------------------------------------------------------------
#include <windows.h>
#include "Resource.h"
#include "GameEngine.h"
#include "Bitmap.h"
#include "Sprite.h"
//-----------------------------------------------------------------
// Global Variables
//-----------------------------------------------------------------
HINSTANCE   _hInstance;
GameEngine* _pGame;
Bitmap*		_pMapsWalls;
Bitmap*		_pMapsFloors;
int         _iCurSlide;
Bitmap*		_p2By2;
Bitmap*		_pLavaBitmap;
Bitmap*		_pFalseWallBitmap;
Bitmap*     _pSpeedBitmap;
Bitmap*     _pCoinBitmap;
Bitmap*     _pVisibleBitmap;
Bitmap*     _pRLWalls;
Bitmap*     _pMenuBackgrn;
int         _iLevel = 1;
int         _musicMode = 0;

int			countdownSeconds = 60*5;
int			frameCounter = 0;
int			framesPerSecond = 15;
bool		countdownActive = true;

bool		timeforLava = false;
int			lava_count = 1;
bool        isGameOver = false;
int         elapsedSeconds = 0;
int         lastLavaSpawnTime = -1;
bool        isSpeedBoostActive;
int         score = 0;
DWORD       speedBoostEndTime;
bool        isScreenDarkened;
DWORD       darkenEndTime;
int         playerLives;
bool        playerInvincible;
DWORD       invincibleEndTime;
int         speed;
int         maxLevel;
DWORD       now;
DWORD       musicDuration;
bool        isMusicActive;
bool        _aiSpawned = false;
bool        isWin;


enum PowerUpType {
    PU_NONE,
    PU_COIN,
    PU_SPEED_DOUBLE,
    PU_VISIBLE
};


std::vector<Sprite*> _pSpriteWall;
std::vector<Sprite*> _pSpriteFalseWall;
std::vector<Sprite*> _pSpriteLava;


Sprite* _pPlayer = nullptr;
Bitmap* _pPlayerBitmap = nullptr;
Bitmap* _pEnemyBitmap = nullptr;
Bitmap* _pBombBitmap = nullptr;
Bitmap* _pEnemyChaseBitmap = nullptr;
Bitmap* _pEnemyPathBitmap = nullptr;

std::vector<Sprite*> _pSpriteAI;


class coord {
public:
    int x;
    int y;
    int dist;
    coord* prev;

public:
    coord(int x, int y) { 
        this->x = x; this->y = y;
        dist = 0; prev = NULL;
    }

    coord(int x, int y, int dist, coord* prev) {
        this->x = x; this->y = y;
        this->dist = dist;
        this->prev = prev;
    }
};

int distance(coord* c1, coord* c2);
int findpathBFS(coord* c1, coord* c2, int** map, int maxrow, int maxcol, int empty, coord** path);

coord** path;

int maxrow = 18, maxcol = 28; 
int** map;
int maxwall = 70, wall;    

HDC hDC;

coord* c1 = new coord(-1, -1), * c2 = new coord(-1, -1);
