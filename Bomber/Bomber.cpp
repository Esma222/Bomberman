//-----------------------------------------------------------------
// Game Bomber Application
// C++ Source - Bomber.cpp
//-----------------------------------------------------------------

//-----------------------------------------------------------------
// Include Files
//-----------------------------------------------------------------

#define NOMINMAX
#include <windows.h>
#include <algorithm>
#include "Bomber.h"
#include <random>
#include <iostream>
#include <windows.h>
#include <string>
#include <queue>
#include <unordered_map>
#include <mmsystem.h>
#pragma comment(lib, "winmm.lib")
#include <wchar.h>
#define _CRT_SECURE_NO_WARNINGS
#include <string>
#define SAFE_DELETE(p) do { if ((p) != nullptr) { delete (p); (p) = nullptr; } } while(0)
#define SAFE_DELETE_ARRAY(p) do { if ((p) != nullptr) { delete[] (p); (p) = nullptr; } } while(0)


struct Bomb {
    Sprite* sprite;
    DWORD dropTime;
    bool exploded;
};

struct PowerUp {
    PowerUpType type;
    RECT position; 
    Sprite* sprite; 
    DWORD startTime;

    PowerUp(PowerUpType t, RECT pos, Sprite* s)
        : type(t), position(pos), sprite(s), startTime(0) {
    }
};

struct TimedLava {
    Sprite* sprite;
    DWORD deleteTime;
};

enum class GameState { MENU, PLAYING };
GameState   gameState = GameState::MENU;

std::vector<PowerUp> _powerUps;
std::vector<Bomb> _bombs;
std::vector<TimedLava> _timedLavas;
std::wstring gameOverText = L"";

//bomba saniye sayacı
DWORD lastBombTime = 0;
const DWORD bombCooldown = 5000; // 5 saniye

int lavaRowIndex = 0; // lav için başlangıç indexi 

bool showLavaWarning = false;
DWORD lavaWarningStartTime = 0;
const DWORD lavaWarningDuration = 1000; // 3 saniye


//-----------------------------------------------------------------
// Game Engine Functions
//-----------------------------------------------------------------
BOOL GameInitialize(HINSTANCE hInstance)
{
    // Create the game engine
    _pGame = new GameEngine(hInstance, TEXT("BOMBERMASK"),
        TEXT("BOMBERMASK"), IDI_ICON, IDI_ICON);
    if (_pGame == NULL)
        return FALSE;

    // Set the frame rate
    _pGame->SetFrameRate(15);

    return TRUE;
}

bool RectsOverlap(const RECT& a, int x, int y, int w = 40, int h = 40) {
    return !(x + w <= a.left || x >= a.right || y + h <= a.top || y >= a.bottom);
}

BOOL SpriteCollision(Sprite* pSpriteHitter, Sprite* pSpriteHittee)
{
    // Swap the sprite velocities so that they appear to bounce
    POINT ptSwapVelocity = pSpriteHitter->GetVelocity();
    pSpriteHitter->SetVelocity(pSpriteHittee->GetVelocity());
    pSpriteHittee->SetVelocity(ptSwapVelocity);
    return TRUE;
}

bool IsObstacleAt(int x, int y, const std::vector<Sprite*>& walls,
    const std::vector<Sprite*>& falseWalls) {
    RECT checkRect = { x, y, x + 40, y + 40 };

    for (Sprite* obs : walls) {
        if (RectsOverlap(obs->GetPosition(), x, y))
            return true;
    }
    for (Sprite* obs : falseWalls) {
        if (RectsOverlap(obs->GetPosition(), x, y))
            return true;
    }

    return false;
}


int distance(coord* c1, coord* c2) {
    int dx, dy;

    dx = abs(c1->x - c2->x);
    dy = abs(c1->y - c2->y);
    return dx + dy;
}

int findpathBFS(coord* c1, coord* c2, int** map, int maxrow, int maxcol, int empty, coord** path) {  // c1:start   c2:end
    int** map2;
    queue<coord*> alt;
    coord* c, * ct;

    SetBkColor(hDC, RGB(255,0,255));
    InvalidateRect(_pGame->GetWindow(), NULL, FALSE);
    // create spare map
    map2 = new int* [maxrow];
    for (int i = 0; i < maxrow; i++) map2[i] = new int[maxcol];
    for (int y = 0; y < maxrow; y++) {
        for (int x = 0; x < maxcol; x++) {
            map2[y][x] = map[y][x];
        }
    }
    alt.push(c1);  // beginning
    while (!alt.empty()) {
        c = (coord*)alt.front();  alt.pop();
        if (map2[c->y][c->x] != empty) continue;
        SetBkColor(hDC, RGB(255, 0, 255));
        InvalidateRect(_pGame->GetWindow(), NULL, FALSE);
        map2[c->y][c->x] = 1;    // tried
        //Sleep(10);

        if (distance(c, c2) <= 1) {  // target found
            int i = 0;
            while (c->prev != NULL) {
                path[i] = c;
                SetBkColor(hDC, RGB(255, 0, 255));
                InvalidateRect(_pGame->GetWindow(), NULL, FALSE);
                c = c->prev;
                i++;
            }
            //Sleep(5000);
            return i;
        }

        if (c->x + 1 < maxcol && map2[c->y][c->x + 1] == 0) alt.push(new coord(c->x + 1, c->y, c->dist + 1, c));
        if (c->y - 1 >= 0 && map2[c->y - 1][c->x] == 0) alt.push(new coord(c->x, c->y - 1, c->dist + 1, c));
        if (c->x - 1 >= 0 && map2[c->y][c->x - 1] == 0) alt.push(new coord(c->x - 1, c->y, c->dist + 1, c));
        if (c->y + 1 < maxrow && map2[c->y + 1][c->x] == 0) alt.push(new coord(c->x, c->y + 1, c->dist + 1, c));
    }
    return -1;
}
struct AIPercent {
    float random;
    float chase;
    float path;
};

AIPercent CalculateAIPercents(int level) {
    // Ters orantılı olarak azalt/arttır: [0.0 - 1.0] arası sınırla
    float r = std::max(0.0f, 0.6f - 0.05f * (level - 1)); // Random azalır
    float p = std::min(0.3f, 0.1f + 0.05f * (level - 1)); // Path artar
    float c = 1.0f - r - p;                               // Geri kalanı Chase

    return { r, c, p };
}

void InitBitmaps(HWND hWindow) {
    if (!_pPlayerBitmap) {
        HDC hDC = GetDC(hWindow);
        _pMapsFloors = new Bitmap(hDC, IDB_MAP_FLOOR, _hInstance);
        _pMapsWalls = new Bitmap(hDC, IDB_MAP_WALL, _hInstance);
        _pFalseWallBitmap = new Bitmap(hDC, IDB_FALSE_WALL, _hInstance);
        _p2By2 = new Bitmap(hDC, IDB_FALSE_WALL, _hInstance);
        _pLavaBitmap = new Bitmap(hDC, IDB_LAVA, _hInstance);
        _pPlayerBitmap = new Bitmap(hDC, IDB_PLAYER, _hInstance);
        _pEnemyBitmap = new Bitmap(hDC, IDB_ENEMY, _hInstance);
        _pBombBitmap = new Bitmap(hDC, IDB_BOMB, _hInstance);
        _pSpeedBitmap = new Bitmap(hDC, IDB_SPEED, _hInstance);
        _pCoinBitmap = new Bitmap(hDC, IDB_COIN, _hInstance);
        _pVisibleBitmap = new Bitmap(hDC, IDB_VISIBLE, _hInstance);
        _pRLWalls = new Bitmap(hDC, IDB_RL_WALL, _hInstance);
        _pMenuBackgrn = new Bitmap(hDC, IDB_MENU_BKGRNG, _hInstance);
        _pEnemyChaseBitmap = new Bitmap(hDC, IDB_ENEMY_CHASE, _hInstance);
        _pEnemyPathBitmap = new Bitmap(hDC, IDB_ENEMY_PATH, _hInstance);
        /*_pGame->PlayMIDISong(TEXT("Music.mid"));
        musicDuration = GetTickCount() + 100000;
        isMusicActive = true;*/
        ReleaseDC(hWindow, hDC);
    }
}
void GameStart(HWND hWindow)
{
    lava_count = 1;
    timeforLava = false;
    elapsedSeconds = 0; 
    maxLevel = 5;
    isSpeedBoostActive = false;
    speedBoostEndTime = 0;


    isScreenDarkened = false;
    darkenEndTime = 0;

    playerLives = 3;
    playerInvincible = false;
    invincibleEndTime = 0;
    speed = 5;

    musicDuration = 0;
    isMusicActive = false;

    isWin = false;

    HDC hDC = GetDC(hWindow);
    srand(GetTickCount());

    InitBitmaps(hWindow);


    RECT    rcBounds = { 0, 0, 40, 40 };

    std::random_device rd;
    std::mt19937 gen(rd());
   // std::uniform_int_distribution<> distribRow(80 / 40, 660 / 40);
   // std::uniform_int_distribution<> distribColumn(0 / 40, 1080 / 40);
    std::uniform_int_distribution<> distribRow(2.1, maxrow - 2);
    std::uniform_int_distribution<> distribColumn(1, maxcol - 3);


    const int cols = 54;
    const int rows = 33;
    int cellSize = 40;



    path = new coord * [1000];
    map = new int* [maxrow];
    for (int i = 0; i < maxrow; i++)
        map[i] = new int[maxcol];

    // Sabit duvarlar: kenarlar + iç ızgara
    for (int y = 0; y < maxrow; y++) {
        for (int x = 0; x < maxcol; x++) {
            map[y][x] = 0;
            if (y == 0 || y == maxrow - 1 || x == 0 || x == maxcol - 1)
                map[y][x] = 100;
            if (y % 2 == 0 && x % 2 == 0)
                map[y][x] = 100;
        }
    }


    int wall = 0;
    int falseWallCounter = 1;
    int startX = 1;
    int startY = 1;
    int goalX = maxcol - 2;
    int goalY = maxrow - 2;

    coord* start = new coord(startX, startY);
    coord* goal = new coord(goalX, goalY);

    while (wall < maxwall ) {
        int x = (rand() % (maxcol - 2)) + 1;
        int y = (rand() % (maxrow - 2)) + 1;

        if ((x % 2 == 0 && y % 2 == 1) || (x % 2 == 1 && y % 2 == 0)) {
            if (map[y][x] != 0) continue;

            int x1, y1, x2, y2;
            if (x % 2 == 1) { x1 = x2 = x; y1 = y - 1; y2 = y + 1; }
            else { y1 = y2 = y; x1 = x - 1; x2 = x + 1; }

            int wallType = (wall < maxwall) ? 101 : 103;
            map[y][x] = wallType;

            coord* c1 = new coord(x1, y1);
            coord* c2 = new coord(x2, y2);

            if (findpathBFS(start, goal, map, maxrow, maxcol, 0, path) < 0) {
                map[y][x] = 0; // Yol kapanıyorsa geri al
            }
            else {
                if (wallType == 101) wall++;
                else falseWallCounter--;
            }
        }
    }

    RECT rcBoundsWall = { 0, 0, 40, 40 };

    std::vector<std::pair<int, int>> realWallPositions;

    for (int y = 0; y < maxrow; y++) {
        for (int x = 0; x < maxcol; x++) {
            if (map[y][x] == 101) {
                realWallPositions.push_back({ x, y });
            }
        }
    }
    int falseWallCount = maxwall;
    if (falseWallCount > (int)realWallPositions.size()) {
        falseWallCount = realWallPositions.size();
    }

    std::shuffle(realWallPositions.begin(), realWallPositions.end(), gen);

    for (int i = 0; i < falseWallCount; i++) {
        int x = realWallPositions[i].first;
        int y = realWallPositions[i].second;

        // Sahte duvara çevir
        map[y][x] = 103;

        if (findpathBFS(start, goal, map, maxrow, maxcol, 0, path) < 0) {
            // Yol kapanmışsa geri al
            map[y][x] = 101;
        }

    }

    for (int y = 0; y < maxrow; y++) {
        for (int x = 0; x < maxcol; x++) {
            if (map[y][x] == 100 || map[y][x] == 101) {
                Sprite* pWall = new Sprite(_p2By2, rcBoundsWall, BA_STOP);
                pWall->SetPosition(x * 40, y * 40);
                _pGame->AddSprite(pWall);
                _pSpriteWall.push_back(pWall);
            }
            else if (map[y][x] == 103) {
                Sprite* pFalseWall = new Sprite(_pFalseWallBitmap, rcBounds, BA_BLOW);
                pFalseWall->SetPosition(x * 40, y * 40);
                _pGame->AddSprite(pFalseWall);
                _pSpriteFalseWall.push_back(pFalseWall);
            }
        }
    }



    int playerX, playerY;
    int tries = 0;
    const int maxTries = 100;
    do {
        playerX = distribColumn(gen) * 40;
        playerY = distribRow(gen) * 40;
        tries++;
    } while (IsObstacleAt(playerX, playerY, _pSpriteWall, _pSpriteFalseWall) && tries < maxTries);

    bool isValid = !IsObstacleAt(playerX, playerY, _pSpriteWall, _pSpriteFalseWall);

    if (!isValid) {
        MessageBox(NULL, TEXT("Oyuncu için uygun konum bulunamadı (erken çıkış)!"), TEXT("HATA"), MB_OK);
        _pPlayer = nullptr;
        return;
    }
    if (tries >= maxTries) {
        MessageBox(NULL, TEXT("Oyuncu için boş konum bulunamadı!"), TEXT("Hata"), MB_OK);
    }
    else {
        _pPlayer = new Sprite(_pPlayerBitmap, rcBounds, BA_WRAP);
        _pPlayer->SetPosition(playerX, playerY);
        _pGame->AddSprite(_pPlayer);
    }
    if (_pPlayer == nullptr) {
        MessageBox(NULL, TEXT("Player new Sprite ile oluşturulamadı!"), TEXT("Hata"), MB_OK);
    }


    int totalAI = 4 + _iLevel;
    AIPercent perc = CalculateAIPercents(_iLevel);


    int numRandom = round(perc.random * totalAI);
    int numChase = round(perc.chase * totalAI);
    int numPath = totalAI - numRandom - numChase;



    // Kurala göre path en fazla diğerlerinden biri kadar olabilir
    int maxAllowedPath = std::min(numRandom, numChase);
    if (numPath > maxAllowedPath) {
        int excess = numPath - maxAllowedPath;
        numPath = maxAllowedPath;
        numRandom += excess / 2;
        numChase += excess / 2;
    }


    auto spawnEnemy = [&](Bitmap* bmp, int count) {
        for (int i = 0; i < count; i++) {
            int x = 0, y = 0;
            int attempts = 0;
            const int maxAttempts = 100;
            bool spawned = false;

            while (attempts < maxAttempts) {
                x = distribColumn(gen) * 40;
                y = distribRow(gen) * 40;
                if (!IsObstacleAt(x, y, _pSpriteWall, _pSpriteFalseWall) && !(x == playerX && y == playerY)) {
                    spawned = true;
                    break;
                }
                attempts++;
            }

            if (spawned) {
                Sprite* enemy = new Sprite(bmp, rcBounds, BA_WRAP);
                enemy->SetPosition(x, y);
                _pGame->AddSprite(enemy);
                _pSpriteAI.push_back(enemy);
            }
            else {
                MessageBox(NULL, TEXT("AI için boş konum bulunamadı!"), TEXT("Uyarı"), MB_OK);
            }
        }
        };

    spawnEnemy(_pEnemyBitmap, numRandom);
    spawnEnemy(_pEnemyChaseBitmap, numChase);
    spawnEnemy(_pEnemyPathBitmap, numPath);


    ReleaseDC(hWindow, hDC);
}



void HandleMenuInput() {
    static bool upPressed = false, downPressed = false, enterPressed = false;
    static bool ePressed = false, zPressed = false, nPressed = false;

   

    // Müzik modu: E (Easy)
    if ((GetAsyncKeyState('E') & 0x8000) && !ePressed) {
        _musicMode = 0;
        ePressed = true;
        InvalidateRect(_pGame->GetWindow(), NULL, FALSE);
    }
    else if (!(GetAsyncKeyState('E') & 0x8000)) {
        ePressed = false;
    }

    // Müzik modu: Z (Zen)
    if ((GetAsyncKeyState('Z') & 0x8000) && !zPressed) {
        _musicMode = 1;
        zPressed = true;
        InvalidateRect(_pGame->GetWindow(), NULL, FALSE);
    }
    else if (!(GetAsyncKeyState('Z') & 0x8000)) {
        zPressed = false;
    }

    // Müzik modu: N (Normal)
    if ((GetAsyncKeyState('N') & 0x8000) && !nPressed) {
        _musicMode = 2;
        nPressed = true;
        InvalidateRect(_pGame->GetWindow(), NULL, FALSE);
    }
    else if (!(GetAsyncKeyState('N') & 0x8000)) {
        nPressed = false;
    }

    // Enter: Oyunu başlat
    if ((GetAsyncKeyState(VK_RETURN) & 0x8000) && !enterPressed) {
        // Müzik moduna göre çal
        switch (_musicMode) {
        case 0:
            _pGame->PlayMIDISong(TEXT("Music.mid"));
            musicDuration = GetTickCount() + 100000;
            isMusicActive = true;
            break;
        case 1:
            _pGame->PlayMIDISong(TEXT("Music3.mid"));
            musicDuration = GetTickCount() + 349000;
            isMusicActive = true;
            break;
        case 2:
            _pGame->PlayMIDISong(TEXT("Music2.mid"));
            musicDuration = GetTickCount() + 45000;
            isMusicActive = true;
            break;
        }
        gameState = GameState::PLAYING;
        enterPressed = true;
        InvalidateRect(_pGame->GetWindow(), NULL, FALSE);
    }
    else if (!(GetAsyncKeyState(VK_RETURN) & 0x8000)) {
        enterPressed = false;
    }
}


void DrawMenu(HDC hdc) {
    _pMenuBackgrn->Draw(hdc, 0, 0);

    SetTextColor(hdc, RGB(255, 255, 255)); 
    SetBkMode(hdc, TRANSPARENT); 

    HFONT hFont = CreateFont(48, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
        ANSI_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS,
        PROOF_QUALITY, DEFAULT_PITCH | FF_DONTCARE, TEXT("Arial"));
    HFONT hOldFont = (HFONT)SelectObject(hdc, hFont);

    TextOut(hdc, 400, 280, L"BOMBERMASK", 10);

    HFONT hSmallFont = CreateFont(22, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        ANSI_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS,
        PROOF_QUALITY, DEFAULT_PITCH | FF_DONTCARE, TEXT("Arial"));
    SelectObject(hdc, hSmallFont);

   

    TextOut(hdc, 400, 360, L"Music Mode:", 11);

    const wchar_t* modes[3] = { L"E - Mode", L"Z - Mode", L"N - Normal Mode" };
    for (int j = 0; j < 3; ++j) {
        if (j == _musicMode)
            TextOut(hdc, 480, 400 + j * 30, L"", 1);
        TextOut(hdc, 480, 400 + j * 30, modes[j], wcslen(modes[j]));
    }

    SelectObject(hdc, hOldFont);
    DeleteObject(hFont);
    DeleteObject(hSmallFont);
}

void GameEnd()
{
    countdownActive = false;
    timeforLava = false;
    _pGame->CloseMIDIPlayer();

    _pGame->StopGameCycle();
}

void GameActivate(HWND hWindow)
{
    HDC   hDC;
}

void GameDeactivate(HWND hWindow)
{
    HDC   hDC;
}

void GamePaint(HDC hDC)
{
    if (gameState == GameState::MENU) {
        DrawMenu(hDC);
        return;
    }

    if (gameState == GameState::PLAYING) {
        RECT    rcBounds = { 0, 0, 40, 40 };

        std::random_device rd;
        std::mt19937 gen(rd());
        std::uniform_int_distribution<> distribRow(60 / 40, 660 / 40);
        std::uniform_int_distribution<> distribColumn(0 / 40, 1080 / 40);
       


        HDC memDC = CreateCompatibleDC(hDC);
        RECT rc;
        GetClientRect(_pGame->GetWindow(), &rc);
        HBITMAP memBitmap = CreateCompatibleBitmap(hDC, rc.right, rc.bottom);
        HBITMAP oldBitmap = (HBITMAP)SelectObject(memDC, memBitmap);

        _pMapsFloors->Draw(memDC, 0, 0, TRUE);

        HDC hDCFloor = CreateCompatibleDC(memDC);
        HBITMAP hbmFloor = _pMapsFloors->GetHBitmap();
        HBITMAP hbmOld = (HBITMAP)SelectObject(hDCFloor, hbmFloor);
        //////////////////////////////////////////////////////////////

    //Put walls which can be detonable.

        

        _pGame->DrawSprites(memDC, hDCFloor);

        SelectObject(hDCFloor, hbmOld);
        DeleteDC(hDCFloor);

        _pMapsWalls->Draw(memDC, 0, 0, TRUE);

        BitBlt(hDC, 0, 0, rc.right, rc.bottom, memDC, 0, 0, SRCCOPY);

        // 4. Cleanup
        SelectObject(memDC, oldBitmap);
        DeleteObject(memBitmap);
        DeleteDC(memDC);


        int minutes = elapsedSeconds / 60;
        int seconds = elapsedSeconds % 60;

        wchar_t levelTime[50];
        swprintf_s(levelTime, L"Level: %d", _iLevel);

        wchar_t bufferTime[50];
        swprintf_s(bufferTime, L"Elapsed Time: %02d:%02d", minutes, seconds);

        wchar_t bufferScore[50];
        swprintf_s(bufferScore, L"Score: %d", score);

        wchar_t lifeBuffer[50];
        swprintf_s(lifeBuffer, L"Lives: %d", playerLives);

        HDC hdc = GetDC(_pGame->GetWindow());
        SetTextColor(hdc, RGB(255, 255, 255));
        SetBkMode(hdc, TRANSPARENT);

        TextOut(hdc, 700, 20, levelTime, wcslen(levelTime));
        TextOut(hdc, 800, 20, bufferTime, wcslen(bufferTime));
        TextOut(hdc, 1000, 20, bufferScore, wcslen(bufferScore));
        TextOut(hdc, 940, 20, lifeBuffer, wcslen(lifeBuffer));

        //bomba sayaci
        wchar_t bombStatus[50];
        DWORD currentTime = GetTickCount();
        int remaining = (int)((bombCooldown - (currentTime - lastBombTime)) / 1000);

        if (currentTime - lastBombTime >= bombCooldown) {
            SetTextColor(hdc, RGB(0, 255, 0)); // yeşil
            swprintf_s(bombStatus, L"Bomb Ready");

        }
        else {
            SetTextColor(hdc, RGB(255, 100, 100)); // kırmızımsı
            swprintf_s(bombStatus, L"Waiting Bomb %d Second", remaining + 1);
        }

        TextOut(hdc, 20, 20, bombStatus, wcslen(bombStatus));


        ReleaseDC(_pGame->GetWindow(), hdc);

        if (isScreenDarkened) {
            now = GetTickCount();
            if (now >= darkenEndTime) {
                isScreenDarkened = false;
            }
            else {
                HDC hdc = GetDC(_pGame->GetWindow());
                HBRUSH hBrush = CreateSolidBrush(RGB(0, 0, 0));
                HBRUSH hOldBrush = (HBRUSH)SelectObject(hdc, hBrush);

                RECT fullScreen = { 0, 0, 1080, 720 };

                RECT playerPos = _pPlayer->GetPosition();
                int radius = 180;  // Oyuncunun etrafındaki açık alanın yarıçapı

                // Işık alanı: merkez karakter, etrafında dairesel aydınlık alan
                HRGN hRgnLight = CreateEllipticRgn(
                    playerPos.left - radius,
                    playerPos.top - radius,
                    playerPos.right + radius,
                    playerPos.bottom + radius
                );

                // Ekran tamamı
                HRGN hRgnScreen = CreateRectRgn(fullScreen.left, fullScreen.top, fullScreen.right, fullScreen.bottom);

                // Karanlık alan: tüm ekran - aydınlık alan
                CombineRgn(hRgnScreen, hRgnScreen, hRgnLight, RGN_DIFF);

                FillRgn(hdc, hRgnScreen, hBrush);

                // Temizlik
                DeleteObject(hRgnLight);
                DeleteObject(hRgnScreen);
                SelectObject(hdc, hOldBrush);
                DeleteObject(hBrush);
                ReleaseDC(_pGame->GetWindow(), hdc);
            }
        }




        if (isGameOver) {
            RECT clientRect;
            GetClientRect(_pGame->GetWindow(), &clientRect);

            int centerX = (clientRect.right - clientRect.left) / 2;
            int centerY = (clientRect.bottom - clientRect.top) / 2;

            SetBkMode(hDC, TRANSPARENT);
            SetTextColor(hDC, RGB(255, 0, 0));
            HFONT hFont = CreateFont(60, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                ANSI_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                DEFAULT_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Arial");
            HFONT hOldFont = (HFONT)SelectObject(hDC, hFont);

            SIZE textSize;
            GetTextExtentPoint32(hDC, gameOverText.c_str(), gameOverText.length(), &textSize);
            TextOut(hDC, centerX - textSize.cx / 2, centerY - textSize.cy / 2,
                gameOverText.c_str(), gameOverText.length());

            SelectObject(hDC, hOldFont);
            DeleteObject(hFont);
        }
    }
}

void CheckPowerUpPickup() {
    RECT playerRect = _pPlayer->GetPosition();

    for (auto it = _powerUps.begin(); it != _powerUps.end(); ) {
        RECT powerUpRect = (*it).sprite->GetPosition();

        if (playerRect.left == powerUpRect.left && playerRect.top == powerUpRect.top) {
            if ((*it).type == PowerUpType::PU_SPEED_DOUBLE) {
                isSpeedBoostActive = true;
                speed = 15;
                speedBoostEndTime = GetTickCount() + 10000;
            }
            if ((*it).type == PowerUpType::PU_COIN) {
                score += 10;
            }
            if ((*it).type == PowerUpType::PU_VISIBLE) {
                isScreenDarkened = true;
                darkenEndTime = GetTickCount() + 20000;
            }

            _pGame->RemoveSprite((*it).sprite);
            it = _powerUps.erase(it);
        }
        else {
            ++it;
        }
    }
}

void HandleKeys() {
    int x = _pPlayer->GetPosition().left;
    int y = _pPlayer->GetPosition().top;
    int newX = x, newY = y;

    if (GetAsyncKeyState(VK_LEFT) & 0x8000) {
        newX -= 40;
    }
    else if (GetAsyncKeyState(VK_RIGHT) & 0x8000) {
        newX += 40;
    }
    else if (GetAsyncKeyState(VK_UP) & 0x8000) {
        newY -= 40;
    }
    else if (GetAsyncKeyState(VK_DOWN) & 0x8000) {
        newY += 40;
    }
    else if (GetAsyncKeyState(VK_SPACE) & 0x8000) {
        DWORD nowTime = GetTickCount();

        if (nowTime - lastBombTime >= bombCooldown) {  // sadece bu kontrol eklendi
            RECT playerRect = _pPlayer->GetPosition();
            POINT bombPos = { playerRect.left, playerRect.top };

            bool alreadyThere = false;
            for (const auto& b : _bombs) {
                RECT br = b.sprite->GetPosition();
                if (br.left == bombPos.x && br.top == bombPos.y)
                    alreadyThere = true;
            }

            if (!alreadyThere) {
                Sprite* bombSprite = new Sprite(_pBombBitmap, playerRect, BA_STOP);
                bombSprite->SetPosition(bombPos.x, bombPos.y);
                _pGame->AddSprite(bombSprite);

                Bomb bomb = { bombSprite, nowTime, false };
                _bombs.push_back(bomb);

                lastBombTime = nowTime;  // son bomba zamanı güncelleniyor
            }
        }
    }


    if (newX >= 0 && newX <= 1080 && newY >= 60 && newY <= 660) {
        if (!IsObstacleAt(newX, newY, _pSpriteWall, _pSpriteFalseWall)) {
            _pPlayer->SetPosition(newX, newY);
            InvalidateRect(_pGame->GetWindow(), NULL, FALSE);
            CheckPowerUpPickup();
        }
    }
}

void CheckPlayerBombLavaCollision() {
    RECT pr = _pPlayer->GetPosition();

    for (const auto& lava : _timedLavas) {
        RECT lr = lava.sprite->GetPosition();

        if (pr.left == lr.left && pr.top == lr.top && !playerInvincible) {
            playerLives--;

            if (playerLives <= 0) {
                isGameOver = true;
            }
            playerInvincible = true;
            invincibleEndTime = GetTickCount() + 2000;
        }
    }
}

void CheckPlayerLavaCollision() {
    RECT rcPlayer = _pPlayer->GetPosition();
    for (Sprite* lava : _pSpriteLava) {
        RECT rcLava;
        rcLava = lava->GetPosition();
        RECT intersect;
        if (IntersectRect(&intersect, &rcPlayer, &rcLava) && !playerInvincible) {
            playerLives--;

            if (playerLives <= 0) {
                isGameOver = true;
            }
            playerInvincible = true;
            invincibleEndTime = GetTickCount() + 2000;
            break;
        }
    }
}

void CheckAIBombLavaCollision() {
    for (auto it = _pSpriteAI.begin(); it != _pSpriteAI.end();) {
        RECT ar = (*it)->GetPosition();
        bool killed = false;

        for (auto& timedLava : _timedLavas) {
            Sprite* lava = timedLava.sprite;
            RECT lr = lava->GetPosition();
            if (ar.left == lr.left && ar.top == lr.top) {
                PlaySound(MAKEINTRESOURCE(ID_SOUND_AIDIED), GetModuleHandle(NULL), SND_RESOURCE | SND_ASYNC);
                _pGame->RemoveSprite(*it);
                it = _pSpriteAI.erase(it);
                killed = true;
                break;
            }
        }

        if (!killed)
            ++it;
    }
}

void CheckPlayerAICollision() {
    RECT rcPlayer = _pPlayer->GetPosition();
    for (Sprite* ai : _pSpriteAI) {
        RECT rcAI;
        rcAI = ai->GetPosition();

        RECT intersect;
        if (IntersectRect(&intersect, &rcPlayer, &rcAI) && !playerInvincible) {

            playerLives--;

            if (playerLives <= 0) {
                isGameOver = true;
            }
            playerInvincible = true;
            invincibleEndTime = GetTickCount() + 2000;
        }
    }
}

void CheckAILavaCollision() {
    for (size_t i = 0; i < _pSpriteAI.size(); ) {
        bool aiDied = false;
        RECT rcAI;
        rcAI = _pSpriteAI[i]->GetPosition();


        for (Sprite* lava : _pSpriteLava) {
            RECT rcLava;
            rcLava = lava->GetPosition();

            RECT intersect;
            if (IntersectRect(&intersect, &rcAI, &rcLava)) {
                PlaySound(MAKEINTRESOURCE(ID_SOUND_AIDIED), GetModuleHandle(NULL), SND_RESOURCE | SND_ASYNC);
                score += 40;
                _pGame->RemoveSprite(_pSpriteAI[i]);
                _pSpriteAI.erase(_pSpriteAI.begin() + i);
                aiDied = true;
                break;
            }
        }
        if (!aiDied)
            ++i;
    }
}

bool IsBombAt(int x, int y) {
    for (const auto& bomb : _bombs) {
        if (!bomb.exploded) {
            RECT r = bomb.sprite->GetPosition();
            if (r.left == x && r.top == y)
                return true;
        }
    }
    return false;
}

void MoveAI_Level2() {
    RECT& rcPlayer = _pPlayer->GetPosition();

    for (Sprite* ai : _pSpriteAI) {
        RECT& rcAI = ai->GetPosition();

        int dx = rcPlayer.left - rcAI.left;
        int dy = rcPlayer.top - rcAI.top;

        int moveX = 0, moveY = 0;

        if (abs(dx) > abs(dy)) {
            moveX = (dx > 0) ? 40 : -40;
        }
        else if (dy != 0) {
            moveY = (dy > 0) ? 40 : -40;
        }

        int newX = rcAI.left + moveX;
        int newY = rcAI.top + moveY;

        if (newX >= 0 && newX <= 1080 && newY >= 60 && newY <= 660 && 
            !IsObstacleAt(newX, newY, _pSpriteWall, _pSpriteFalseWall) && !IsBombAt(newX, newY)) {
            ai->SetPosition(newX, newY);
        }
    }
}

struct Point {
    int x, y;
    bool operator==(const Point& other) const { return x == other.x && y == other.y; }
};

struct PointHash {
    std::size_t operator()(const Point& p) const {
        return std::hash<int>()(p.x) ^ (std::hash<int>()(p.y) << 1);
    }
};

std::vector<Point> BFSPath(Point start, Point goal, const std::vector<Sprite*>& walls, const std::vector<Sprite*>& falseWalls) {
    std::queue<Point> q;
    std::unordered_map<Point, Point, PointHash> came_from;
    std::unordered_map<Point, bool, PointHash> visited;

    int dx[] = { 0, -40, 40, 0 };
    int dy[] = { -40, 0, 0, 40 };

    q.push(start);
    visited[start] = true;

    while (!q.empty()) {
        Point current = q.front(); q.pop();

        if (current.x == goal.x && current.y == goal.y)
            break;

        for (int i = 0; i < 4; ++i) {
            Point next = { current.x + dx[i], current.y + dy[i] };

            if (next.x < 0 || next.x >= 1080 || next.y < 0 || next.y >= 680)
                continue;
            if (visited[next])
                continue;
            if (IsObstacleAt(next.x, next.y, walls, falseWalls) || IsBombAt(next.x, next.y))
                continue;

            q.push(next);
            visited[next] = true;
            came_from[next] = current;
        }
    }

    //If there is no avaliable path return empty.
    if (came_from.find(goal) == came_from.end())
        return {};

    //Add path reverse order.
    std::vector<Point> path;
    Point current = goal;
    while (!(current.x == start.x && current.y == start.y)) {
        path.push_back(current);
        current = came_from[current];
    }
    std::reverse(path.begin(), path.end());
    return path;
}

void MoveAI_BFS() {
    RECT playerPos = _pPlayer->GetPosition();
    Point goal = { playerPos.left, playerPos.top };

    for (Sprite* ai : _pSpriteAI) {
        RECT aiPos = ai->GetPosition();
        Point start = { aiPos.left, aiPos.top };

        auto path = BFSPath(start, goal, _pSpriteWall, _pSpriteFalseWall);
        if (!path.empty()) {
            int newX = path[0].x;
            int newY = path[0].y;

            if (newX >= 0 && newX <= 1080 && newY >= 60 && newY <= 660) {
                ai->SetPosition(newX, newY);
            }
        }
    }
}

bool IsWallAt(int x, int y) {
    for (auto wall : _pSpriteWall) {
        RECT r = wall->GetPosition();
        if (x >= r.left && x < r.right && y >= r.top && y < r.bottom) {
            return true;
        }
    }
    return false;
}

void SpawnPowerUpAt(int x, int y) {
    int powerUpType = rand() % 4;

    RECT powerUpRect = { 0, 0, 40, 40 };
    Sprite* powerUpSprite = nullptr;
    bool isNull = false;
    switch (powerUpType) {
    case 0:
        isNull = true;
        break;
    case 1:
        powerUpSprite = new Sprite(_pCoinBitmap, powerUpRect, BA_STOP);
        break;
    case 2:
        powerUpSprite = new Sprite(_pSpeedBitmap, powerUpRect, BA_STOP);
        break;
    case 3:
        powerUpSprite = new Sprite(_pVisibleBitmap, powerUpRect, BA_STOP);
        break;
    }

    if (!isNull) {
        powerUpSprite->SetPosition(x, y);
        _pGame->AddSprite(powerUpSprite);

        PowerUp pu(static_cast<PowerUpType>(powerUpType),
            { x, y, x + 40, y + 40 }, powerUpSprite);

        _powerUps.push_back(pu);
    }
}

void AIMovement() {
    static int aiMoveCounter = 0;
    aiMoveCounter++;
    if (aiMoveCounter % speed == 0) {
        for (Sprite* ai : _pSpriteAI) {
            Bitmap* bmp = ai->GetBitmap();

            if (bmp == _pEnemyBitmap) {
                // RANDOM
                int dir = rand() % 4;
                int dx = 0, dy = 0;

                switch (dir) {
                case 0: dx = -40; break; // Left
                case 1: dx = 40; break;  // Right
                case 2: dy = -40; break; // Up
                case 3: dy = 40; break;  // Down
                }

                RECT currentPos = ai->GetPosition();
                int newX = currentPos.left + dx;
                int newY = currentPos.top + dy;

                if (newX >= 0 && newX <= 1080 && newY >= 60 && newY <= 660 &&
                    !IsObstacleAt(newX, newY, _pSpriteWall, _pSpriteFalseWall)) {
                    ai->SetPosition(newX, newY);
                }
            }
            else if (bmp == _pEnemyChaseBitmap) {
                // CHASE (LEVEL 2 davranışı)
                RECT playerPos = _pPlayer->GetPosition();
                RECT aiPos = ai->GetPosition();

                int dx = playerPos.left - aiPos.left;
                int dy = playerPos.top - aiPos.top;

                int moveX = 0, moveY = 0;

                if (abs(dx) > abs(dy)) {
                    moveX = (dx > 0) ? 40 : -40;
                }
                else if (dy != 0) {
                    moveY = (dy > 0) ? 40 : -40;
                }

                int newX = aiPos.left + moveX;
                int newY = aiPos.top + moveY;

                if (newX >= 0 && newX <= 1080 && newY >= 60 && newY <= 660 &&
                    !IsObstacleAt(newX, newY, _pSpriteWall, _pSpriteFalseWall) && !IsBombAt(newX, newY)) {
                    ai->SetPosition(newX, newY);
                }
            }
            else if (bmp == _pEnemyPathBitmap) {
                // PATHFINDING (BFS)
                RECT playerPos = _pPlayer->GetPosition();
                Point goal = { playerPos.left, playerPos.top };

                RECT aiPos = ai->GetPosition();
                Point start = { aiPos.left, aiPos.top };

                auto path = BFSPath(start, goal, _pSpriteWall, _pSpriteFalseWall);
                if (!path.empty()) {
                    int newX = path[0].x;
                    int newY = path[0].y;

                    if (newX >= 0 && newX <= 1080 && newY >= 60 && newY <= 660) {
                        ai->SetPosition(newX, newY);
                    }
                }
            }
        }
    }
}


void BombExplosion() {
    RECT lavaRect = { 0, 0, 40, 40 };

    for (auto& bomb : _bombs) {
        if (!bomb.exploded && now - bomb.dropTime >= 3000) {
            PlaySound(MAKEINTRESOURCE(ID_SOUND_EXPLOSION), GetModuleHandle(NULL), SND_RESOURCE | SND_ASYNC);
            RECT br = bomb.sprite->GetPosition();
            int bx = br.left;
            int by = br.top;

            std::vector<POINT> explosionArea;
            explosionArea.push_back({ bx, by });  // Merkez

            int directions[4][2] = {
                { 40, 0 },  // sağ
                { -40, 0 }, // sol
                { 0, -40 }, // yukarı
                { 0, 40 }   // aşağı
            };

            for (auto& dir : directions) {
                for (int i = 1; i <= 2; ++i) {
                    int ex = bx + dir[0] * i;
                    int ey = by + dir[1] * i;

                    if (IsWallAt(ex, ey)) break;

                    explosionArea.push_back({ ex, ey });
                }
            }

            for (auto pt : explosionArea) {
                if (IsWallAt(pt.x, pt.y)) continue;

                // Yeni kontrol: 20x20'lik lava ile 40x40'lık false wall çakışıyor mu?
                RECT explosionRect = { pt.x, pt.y, pt.x + 40, pt.y + 40 };

                for (auto it = _pSpriteFalseWall.begin(); it != _pSpriteFalseWall.end(); ) {
                    RECT wallRect = (*it)->GetPosition();
                    RECT intersect;
                    if (IntersectRect(&intersect, &wallRect, &explosionRect)) {
                        (*it)->SetHidden(true);
                        _pGame->RemoveSprite(*it);
                        it = _pSpriteFalseWall.erase(it);
                        SpawnPowerUpAt(wallRect.left, wallRect.top);
                        break;
                    }
                    else {
                        ++it;
                    }
                }

                Sprite* lava = new Sprite(_pLavaBitmap, lavaRect, BA_STOP);
                lava->SetPosition(pt.x, pt.y);
                _pGame->AddSprite(lava);
                _pSpriteLava.push_back(lava);
                now = GetTickCount();
                _timedLavas.push_back({ lava, now + 1000 });

                // Player
                RECT pr = _pPlayer->GetPosition();
                if (pr.left == pt.x && pr.top == pt.y && !playerInvincible) {
                    playerLives--;
                    if (playerLives <= 0) {
                        isGameOver = true;
                    }
                    playerInvincible = true;
                    invincibleEndTime = GetTickCount() + 2000;
                }

                // AI
                for (auto it = _pSpriteAI.begin(); it != _pSpriteAI.end();) {
                    RECT ar = (*it)->GetPosition();
                    if (ar.left == pt.x && ar.top == pt.y) {
                        PlaySound(MAKEINTRESOURCE(ID_SOUND_AIDIED), GetModuleHandle(NULL), SND_RESOURCE | SND_ASYNC);
                        _pGame->RemoveSprite(*it);
                        it = _pSpriteAI.erase(it);
                        score += 40;
                    }
                    else {
                        ++it;
                    }
                }
            }

            _pGame->RemoveSprite(bomb.sprite);
            bomb.exploded = true;
        }
    }

    now = GetTickCount();
    for (auto it = _timedLavas.begin(); it != _timedLavas.end(); ) {
        if (now >= it->deleteTime) {
            it->sprite->SetHidden(true);
            _pGame->RemoveSprite(it->sprite);
            _pSpriteLava.erase(
                std::remove(_pSpriteLava.begin(), _pSpriteLava.end(), it->sprite),
                _pSpriteLava.end()
            );
            it = _timedLavas.erase(it);
        }
        else {
            ++it;
        }
    }
}

void ClearLevelData() {
    // Oyun motorundaki tüm sprite'ları temizle
    _pGame->CleanupSprites();

    // Sprite vektörlerini temizle
    _pSpriteWall.clear();
    _pSpriteFalseWall.clear();
    _pSpriteAI.clear();
    _bombs.clear();
    _powerUps.clear();
    _timedLavas.clear();

    countdownActive = false;
    timeforLava = false;
    isSpeedBoostActive = false;
    isScreenDarkened = false;
    playerInvincible = false;
    _aiSpawned = false;
}


void GameCycle()
{
  if (gameState == GameState::MENU) {
        HandleMenuInput();
        return;
    }
    /*if (!_aiSpawned) {
        SpawnEnemiesForLevel();
        _aiSpawned = true;  // Bir kere çağrıldı işaretle
    }*/
    if (gameState == GameState::PLAYING) {
        if (_pGame->GetSleep()) {
            return;
        }

        if (!isGameOver) {
            if (_pSpriteAI.empty()) {
                isGameOver = true;
                gameOverText = L"KAZANDIN!";
                isWin = true;
               // _pGame->StopGameCycle();
                if (isWin) {
                    _iLevel++;
                    isWin = false;
                    isGameOver = false;
                    if (_iLevel > maxLevel) {
                        MessageBoxW(NULL, L"Tebrikler! Oyunu kazandınız!", L"Bitti", MB_OK);
                        gameState = GameState::MENU;
                        return;
                    }
                    ClearLevelData();
                    Sleep(50);
                    GameStart(_pGame->GetWindow());  // Yeni level başlasın
                }
            }
        }
        else {
            gameOverText = L"GAME OVER";
            countdownActive = false;
            _pGame->StopGameCycle();
        }

        HandleKeys();

        //If player get a speed power up, enemies will be slover. After 5 second, make it turn normal.
        now = GetTickCount();
        if (isSpeedBoostActive && now >= speedBoostEndTime) {
            isSpeedBoostActive = false;
            speed = 5;
        }

        //If player lost a life. It will be invincible for 2 second. If 2 second is passed, make it false.
        if (playerInvincible && now >= invincibleEndTime) {
            playerInvincible = false;
        }

        //If player lost a life. It will be invincible for 2 second. If 2 second is passed, make it false.
        if (isMusicActive && now >= musicDuration) {
            isMusicActive = false;
            switch (_musicMode) {
            case 0:
                _pGame->PlayMIDISong(TEXT("Music.mid"));
                break;
            case 1:
                _pGame->PlayMIDISong(TEXT("Music3.mid"));
                break;
            case 2:
                _pGame->PlayMIDISong(TEXT("Music2.mid"));
                break;
            }
        }

        //If player has been playing for 3 minutes and game did not finish, add lavas.
        if (countdownActive) {
            frameCounter++;

            if (frameCounter >= framesPerSecond) {
                frameCounter = 0;
                elapsedSeconds++;

                if (elapsedSeconds >= 180 && !timeforLava) {
                    timeforLava = true;
                    showLavaWarning = true;
                    lavaWarningStartTime = GetTickCount();
                }

                InvalidateRect(_pGame->GetWindow(), NULL, FALSE);
            }
        }
        AIMovement();
        BombExplosion();

        static int startupDelay = 0;
        startupDelay++;

        if (startupDelay > 30) { 
            // AI ↔ Player collision
            CheckPlayerAICollision();
            // Bomb/Lava ↔ Player collision
            CheckPlayerBombLavaCollision();
            CheckPlayerLavaCollision();
            // AI ↔ Bomb/Lava collision
            CheckAILavaCollision();
            // AI ↔ Bomb/Lava collision
            CheckAIBombLavaCollision();
        }

        _bombs.erase(std::remove_if(_bombs.begin(), _bombs.end(),
            [](const Bomb& b) { return b.exploded; }), _bombs.end());
    }
}