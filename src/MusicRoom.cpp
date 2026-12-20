#include "Lang.hpp"
#include "lang/LangPack.hpp"
#include "MusicRoom.hpp"
#include "TextHelper.hpp"
#include <cstring>

#include "AnmIdx.hpp"
#include "AnmManager.hpp"
#include "AsciiManager.hpp"
#include "Chain.hpp"
#include "Controller.hpp"
#include "FileSystem.hpp"
#include "SoundPlayer.hpp"
#include "Supervisor.hpp"

ZunResult MusicRoom::CheckInputEnable()
{
    i32 i;

    if (this->waitFramesCounter == 0)
    {
        for (i = 0; i < ARRAY_SIZE_SIGNED(this->titleSprites); i++)
        {
            if (this->cursor == i)
            {
                this->titleSprites[i].pendingInterrupt = 1;
            }
            else
            {
                this->titleSprites[i].pendingInterrupt = 2;
            }
        }
        for (i = 0; i < ARRAY_SIZE_SIGNED(this->descriptionSprites); i++)
        {
            this->descriptionSprites[i].pendingInterrupt = 1;
        }
    }
    if (this->waitFramesCounter >= 8)
    {
        this->enableInput = TRUE;
    }
    return ZUN_SUCCESS;
}

i32 MusicRoom::ProcessInput()
{
    char descBuf[66];
    i32 i;

    if (WAS_PRESSED_RAW(TH_BUTTON_UP))
    {
        this->cursor--;
        if (this->cursor < 0)
        {
            this->cursor = this->numDescriptors - 1;
            this->listingOffset = this->numDescriptors - 10;
            if (this->listingOffset < 0)
            {
                this->listingOffset = 0;
            }
        }
        else if (this->listingOffset > this->cursor)
        {
            this->listingOffset = this->cursor;
        }
        for (i = 0; i < ARRAY_SIZE_SIGNED(this->titleSprites); i++)
        {
            if (this->cursor == i)
            {
                this->titleSprites[i].pendingInterrupt = 1;
            }
            else
            {
                this->titleSprites[i].pendingInterrupt = 2;
            }
        }
    }
    if (WAS_PRESSED_RAW(TH_BUTTON_DOWN))
    {
        this->cursor = this->cursor + 1;
        if (this->cursor >= this->numDescriptors)
        {
            this->cursor = 0;
            this->listingOffset = 0;
        }
        else
        {
            if (this->listingOffset <= this->cursor - 10)
            {
                this->listingOffset = this->cursor - 9;
            }
        }
        for (i = 0; i < ARRAY_SIZE_SIGNED(this->titleSprites); i++)
        {
            if (this->cursor == i)
            {
                this->titleSprites[i].pendingInterrupt = 1;
            }
            else
            {
                this->titleSprites[i].pendingInterrupt = 2;
            }
        }
    }
    if (WAS_PRESSED_RAW(TH_BUTTON_SELECTMENU))
    {
        this->selectedIdx = this->cursor;
        if (g_Supervisor.cfg.preloadBgm)
        {
            g_SoundPlayer.StartBGM("thbgm.dat");
        }
        g_Supervisor.PlayAudio(this->trackDescriptors[this->selectedIdx].path);
        for (i = 0; i < ARRAY_SIZE_SIGNED(this->descriptionSprites); i++)
        {
            memset(descBuf, 0, sizeof(descBuf));
            memcpy(descBuf, this->trackDescriptors[this->selectedIdx].description[i], 64);
            // mister: the comment of the language the room was opened in (Lang)
            const std::vector<std::string> cmt = Lang::MusicComment(Lang::MusicLang(), this->selectedIdx + 1);
            if (!cmt.empty())
            {
                this->descriptionSprites[i].active = (size_t)i < cmt.size() && !cmt[i].empty();
                if (this->descriptionSprites[i].active)
                {
                    Lang::DrawText(this->descriptionSprites + i, Lang::KIND_MUSIC_COMMENT, Lang::MusicLang(), 0xffe0c0,
                                   0x300000, cmt[i].c_str());
                }
            }
            else if (descBuf[0] != '\0')
            {
                this->descriptionSprites[i].active = 1;
                AnmManager::DrawVmTextFmt(g_AnmManager, this->descriptionSprites + i, 0xffe0c0,
                                          0x300000, descBuf);
            }
            else
            {
                this->descriptionSprites[i].active = 0;
            }
            this->descriptionSprites[i].pendingInterrupt = 1;
        }
    }
    if (WAS_PRESSED_RAW(TH_BUTTON_RETURNMENU))
    {
        g_Supervisor.curState = SUPERVISOR_STATE_MAINMENU;
        return 1;
    }

    return 0;
}

u32 MusicRoom::OnUpdate(MusicRoom *arg)
{
    i32 iVar1;
    i32 i;

    iVar1 = arg->enableInput;
recheck:
    switch (arg->enableInput)
    {
    case 0:
        if (!arg->CheckInputEnable())
        {
            break;
        }
        goto recheck;
    case 1:
        if (arg->ProcessInput())
        {
            return CHAIN_CALLBACK_RESULT_CONTINUE_AND_REMOVE_JOB;
        }
    default:
        break;
    }
    if (iVar1 != arg->enableInput)
    {
        arg->waitFramesCounter = 0;
    }
    else
    {
        arg->waitFramesCounter++;
    }
    g_AnmManager->ExecuteScript(&arg->vm[0]);
    for (i = 0; i < ARRAY_SIZE_SIGNED(arg->titleSprites); i++)
    {
        g_AnmManager->ExecuteScript(&arg->titleSprites[i]);
    }
    for (i = 0; i < ARRAY_SIZE_SIGNED(arg->descriptionSprites); i++)
    {
        g_AnmManager->ExecuteScript(&arg->descriptionSprites[i]);
    }
    return CHAIN_CALLBACK_RESULT_CONTINUE;
}

u32 MusicRoom::OnDraw(MusicRoom *arg)
{
    ZunVec3 stringPos;
    char arrowText[4];
    i32 i;

    arrowText[0] = 127;
    arrowText[1] = '\0';
    g_AnmManager->SetTexture(0);
    g_AnmManager->CopySurfaceToBackBuffer(0, 0, 0, 0, 0);
    g_AnmManager->DrawNoRotation(&arg->vm[0]);
    for (i = arg->listingOffset; i < arg->listingOffset + 10; i++)
    {
        if (i >= arg->numDescriptors)
        {
            break;
        }
        g_AsciiManager.SetColor(arg->titleSprites[i].color.color);
        arg->titleSprites[i].pos.x = 93.0f;
        arg->titleSprites[i].pos.y = (f32)((i + 1 - arg->listingOffset) * 18) + 104.0f - 20.0f;
        arg->titleSprites[i].pos.z = 0.0f;
        g_AnmManager->DrawNoRotation(arg->titleSprites + i);
        stringPos = arg->titleSprites[i].pos;
        stringPos.x -= 60.0f;
        if (arg->cursor == i)
        {
            g_AsciiManager.AddString(&stringPos, arrowText);
        }
        stringPos.x += 15.0f;
        AsciiManager::AddFormatText(&g_AsciiManager, &stringPos, "%2d.", i + 1);
    }
    i++;
    for (i = 0; i < ARRAY_SIZE_SIGNED(arg->descriptionSprites); i++)
    {
        g_AnmManager->DrawNoRotation(&arg->descriptionSprites[i]);
    }
    g_AsciiManager.color = 0xffffffff;
    return CHAIN_CALLBACK_RESULT_CONTINUE;
}

// mister: the parse of musiccmt.txt (the loop AddedCallback had), shared with PrerenderAhead: the descriptors read
//   into DESCRIPTORS, their number returned
static i32 ParseTrackDescriptors(TrackDescriptor *descriptors, char *firstChar, u32 size)
{
    char *curChar = firstChar;
    i32 offset;
    i32 charIdx;
    i32 lineIdx;
    offset = -1;
    while (((uintptr_t)curChar - (uintptr_t)firstChar) < size)
    {
        if (*curChar == '@')
        {
            curChar++;
            offset++;
            charIdx = 0;
            while (*curChar != '\n' && *curChar != '\r')
            {
                descriptors[offset].path[charIdx] = *curChar;
                curChar++;
                charIdx++;
                if (((uintptr_t)curChar - (uintptr_t)firstChar) >= size)
                {
                    goto LAB_0043b195;
                }
            }
            while (*curChar == '\n' || *curChar == '\r')
            {
                curChar++;
                if (((uintptr_t)curChar - (uintptr_t)firstChar) >= size)
                {
                    goto LAB_0043b195;
                }
            }
            charIdx = 0;
            while (*curChar != '\n' && *curChar != '\r')
            {
                descriptors[offset].title[charIdx] = *curChar;
                curChar++;
                charIdx++;
                if (((uintptr_t)curChar - (uintptr_t)firstChar) >= size)
                {
                    goto LAB_0043b195;
                }
            }
            while (*curChar == '\n' && *curChar == '\r')
            {
                curChar++;
                if (((uintptr_t)curChar - (uintptr_t)firstChar) >= size)
                {
                    goto LAB_0043b195;
                }
            }
            for (lineIdx = 0; lineIdx < ARRAY_SIZE_SIGNED(MusicRoom::descriptionSprites); lineIdx++)
            {
                if (*curChar == '@')
                {
                    break;
                }

                memset(descriptors[offset].description[lineIdx], 0,
                       sizeof(descriptors[offset].description[lineIdx]));
                charIdx = 0;
                while (*curChar != '\n' && *curChar != '\r')
                {
                    descriptors[offset].description[lineIdx][charIdx] = *curChar;
                    curChar++;
                    charIdx++;
                    if (((uintptr_t)curChar - (uintptr_t)firstChar) >= size)
                    {
                        goto LAB_0043b195;
                    }
                }
                while (*curChar == '\n' || *curChar == '\r')
                {
                    curChar++;
                    if (((uintptr_t)curChar - (uintptr_t)firstChar) >= size)
                    {
                        goto LAB_0043b195;
                    }
                }
            }
        }
        else
        {
            curChar++;
        }
    }
LAB_0043b195:
    return offset + 1;
}

ZunResult MusicRoom::AddedCallback(MusicRoom *arg)
{
    char lineCharBuffer[66];
    char *firstChar;
    char *curChar;
    i32 offset;
    Lang::BeginMusicRoom(); // mister: the room's text in the language set as it opens
    if (g_AnmManager->LoadSurface(0, "data/result/music.jpg") != ZUN_SUCCESS)
    {
        return ZUN_ERROR;
    }
    if (g_AnmManager->LoadAnms(ANM_FILE_MUSIC, "data/music00.anm", ANM_OFFSET_MUSIC) != ZUN_SUCCESS)
    {
        return ZUN_ERROR;
    }

    g_AnmManager->SetAnmIdxAndExecuteScript(&arg->vm[0], ANM_SCRIPT_MUSIC);
    arg->waitFramesCounter = 0;
    curChar = (char *)FileSystem::OpenFile("data/musiccmt.txt", 0);
    firstChar = curChar;
    if ((u8 *)curChar == NULL)
    {
        return ZUN_ERROR;
    }

    arg->trackDescriptors = new TrackDescriptor[MAX_TRACK_DESCRIPTORS];
    arg->numDescriptors = ParseTrackDescriptors(arg->trackDescriptors, firstChar, g_LastFileSize);
    for (offset = 0; offset < arg->numDescriptors; offset++)
    {
        g_AnmManager->SetAnmIdxAndExecuteScript(&arg->titleSprites[offset],
                                                offset + ANM_SCRIPT_MUSIC_TITLE);
        // mister: the title in the Language setting's language as the room opens (Lang), else the game's
        if (!Lang::DrawText(arg->titleSprites + offset, Lang::KIND_MUSIC_TITLE, Lang::MusicLang(), 0xc0e0ff,
                            0x302080,
                            Lang::Pack(Lang::MusicLang()) != NULL ? Lang::Pack(Lang::MusicLang())->Theme(offset + 1)
                                                                   : NULL))
        {
            AnmManager::DrawVmTextFmt(g_AnmManager, arg->titleSprites + offset, 0xc0e0ff, 0x302080,
                                      arg->trackDescriptors[offset].title);
        }
        arg->titleSprites[offset].pos.x = 93.0f;
        arg->titleSprites[offset].pos.y = (f32)((offset + 1) * 18) + 104.0f - 20.0f;
        arg->titleSprites[offset].pos.z = 0.0f;
        arg->titleSprites[offset].anchor = 3;
    }
    for (offset = 0; offset < ARRAY_SIZE_SIGNED(arg->descriptionSprites); offset++)
    {
        g_AnmManager->SetAnmIdxAndExecuteScript(&arg->descriptionSprites[offset],
                                                offset + ANM_SCRIPT_TEXT_MUSIC_DESC);
        memset(lineCharBuffer, 0, sizeof(lineCharBuffer));
        memcpy(lineCharBuffer, arg->trackDescriptors[arg->selectedIdx].description[offset], 64);
        const std::vector<std::string> cmt = Lang::MusicComment(Lang::MusicLang(), arg->selectedIdx + 1);
        if (!cmt.empty())
        {
            arg->descriptionSprites[offset].active = (size_t)offset < cmt.size() && !cmt[offset].empty();
            if (arg->descriptionSprites[offset].active)
            {
                Lang::DrawText(arg->descriptionSprites + offset, Lang::KIND_MUSIC_COMMENT, Lang::MusicLang(),
                               0xffe0c0, 0x300000, cmt[offset].c_str());
            }
        }
        else if (*lineCharBuffer != '\0')
        {
            arg->descriptionSprites[offset].active = 1;
            AnmManager::DrawVmTextFmt(g_AnmManager, arg->descriptionSprites + offset, 0xffe0c0,
                                      0x300000, (char *)&lineCharBuffer);
        }
        else
        {
            arg->descriptionSprites[offset].active = 0;
        }
    }
    // mister: every track's description lines drawn ahead on the second core (TextHelper::Prerender), with their
    //   pixels as a description line's sprite has them (x 0, 512 x 256, the colours above): choosing a track draws its
    //   lines in one frame
    const TextComposeAsk descAsk = {0, 512, 256, 15, 0xffe0c0, 0x300000};
    for (offset = 0; offset < arg->numDescriptors; offset++)
    {
        for (i32 line = 0; line < 8; line++)
        {
            char buf[65];
            memcpy(buf, arg->trackDescriptors[offset].description[line], 64);
            buf[64] = '\0';
            if (buf[0] != '\0')
            {
                TextHelper::Prerender(buf, 15, &descAsk, 1);
            }
        }
    }
    free(firstChar);
    return ZUN_SUCCESS;
}

ZunResult MusicRoom::DeletedCallback(MusicRoom *arg)
{
    delete arg->trackDescriptors;
    arg->trackDescriptors = NULL;
    g_AnmManager->ReleaseSurface(0);
    g_AnmManager->ReleaseAnm(ANM_FILE_MUSIC_0);
    g_AnmManager->ReleaseAnm(ANM_FILE_MUSIC_1);
    g_Chain.Cut(arg->drawChain);
    arg->drawChain = NULL;
    return ZUN_SUCCESS;
}

static MusicRoom g_MusicRoom;

// mister: the music room's track titles and the description lines of the track it will show drawn ahead on the second
//   core (TextHelper::Prerender), with their pixels as the sprites have them (the titles: x 0, 512 x 512, the title
//   colours; the description lines as in AddedCallback), so that entering the music room takes them made already:
//   asked when the title menu starts
void MusicRoom::PrerenderAhead()
{
    char *firstChar = (char *)FileSystem::OpenFile("data/musiccmt.txt", 0);
    if (firstChar == NULL)
    {
        return;
    }
    TrackDescriptor *descriptors = new TrackDescriptor[MAX_TRACK_DESCRIPTORS]();
    const i32 count = ParseTrackDescriptors(descriptors, firstChar, g_LastFileSize);
    free(firstChar);
    const TextComposeAsk titleAsk = {0, 512, 512, 15, 0xc0e0ff, 0x302080};
    const TextComposeAsk descAsk = {0, 512, 256, 15, 0xffe0c0, 0x300000};
    for (i32 i = 0; i < count; i++)
    {
        // a title is DrawVmTextFmt's format string: one with a '%' is left to be drawn as it is now
        if (std::strchr(descriptors[i].title, '%') == NULL)
        {
            TextHelper::Prerender(descriptors[i].title, 15, &titleAsk, 1);
        }
    }
    if (g_MusicRoom.selectedIdx >= 0 && g_MusicRoom.selectedIdx < count)
    {
        for (i32 line = 0; line < ARRAY_SIZE_SIGNED(g_MusicRoom.descriptionSprites); line++)
        {
            char buf[66] = {};
            std::memcpy(buf, descriptors[g_MusicRoom.selectedIdx].description[line], 64);
            if (buf[0] != '\0' && std::strchr(buf, '%') == NULL)
            {
                TextHelper::Prerender(buf, 15, &descAsk, 1);
            }
        }
    }
    delete[] descriptors;
    Lang::MusicAhead(); // the translations' titles and comments (Lang)
    // and its background picture and its anm file made ahead (AnmManager::PreloadSurface, PreloadAnm)
    AnmManager::PreloadSurface("data/result/music.jpg");
    AnmManager::PreloadAnm("data/music00.anm");
}

ZunResult MusicRoom::RegisterChain()
{
    MusicRoom *musicRoom = &g_MusicRoom;

    musicRoom->calcChain = g_Chain.CreateElem((ChainCallback)OnUpdate);
    musicRoom->calcChain->arg = musicRoom;
    musicRoom->calcChain->addedCallback = (ChainLifecycleCallback)AddedCallback;
    musicRoom->calcChain->deletedCallback = (ChainLifecycleCallback)DeletedCallback;
    if (g_Chain.AddToCalcChain(musicRoom->calcChain, CHAIN_PRIO_CALC_MUSICROOM))
    {
        return ZUN_ERROR;
    }

    musicRoom->drawChain = g_Chain.CreateElem((ChainCallback)OnDraw);
    musicRoom->drawChain->arg = musicRoom;
    g_Chain.AddToDrawChain(musicRoom->drawChain, CHAIN_PRIO_DRAW_MUSICROOM);

    return ZUN_SUCCESS;
}
