#ifndef THEME_H
#define THEME_H
#include <SDL.h>

typedef enum { AIR_SNOW, AIR_SPORES, AIR_EMBERS, AIR_MOTES, AIR_DRIPS } Air;
typedef struct {
    const char *name;
    SDL_Color bg_top, bg_bot, rock, edge, crystal, water;
    const char *cap;                 /* two chars on top of rock          */
    const char *fill[3];             /* rock texture                      */
    const char *floor_deco;          /* little things that grow on floors */
    const char *hang_deco;           /* things hanging from ceilings      */
    Air air;
} Theme;

static const Theme THEMES[] = {
  { "Frozen Hollow",   {10,16,30,255}, {4,6,12,255},  {130,160,200,255}, {225,240,255,255}, {140,230,255,255}, {90,170,255,255},  "==", {"##","%#","#%"}, ",'.",  "vV'", AIR_SNOW },
  { "Violet Caverns",  {22,10,32,255}, {7,4,12,255},  {140,105,180,255}, {215,170,255,255}, {240,150,255,255}, {130,110,255,255}, "~=", {"&#","#&","##"}, "*'.",  "|!:", AIR_MOTES },
  { "Moss Depths",     {8,24,20,255},  {3,9,8,255},   {95,135,115,255},  {140,225,140,255}, {170,255,200,255}, {70,200,190,255},  "\"\"", {"@#","#%","%@"}, "\"y,", "}{|", AIR_SPORES },
  { "Ember Rift",      {32,12,8,255},  {12,4,3,255},  {160,100,90,255},  {255,170,110,255}, {255,205,110,255}, {255,120,60,255},  "^=", {"##","#:",":#"}, ".,^",  "'!v", AIR_EMBERS },
  { "Sunken Ruins",    {6,20,32,255},  {2,8,14,255},  {115,140,150,255}, {180,215,205,255}, {120,255,230,255}, {60,150,220,255},  "=-", {"[]","][","##"}, "_.n",  "|:'", AIR_DRIPS },
  { "Rose Quartz",     {32,10,22,255}, {11,3,8,255},  {180,115,145,255}, {255,190,215,255}, {255,170,200,255}, {190,130,255,255}, "==", {"<>","##","><"}, "*+.",  "vY'", AIR_MOTES },
  { "Amber Grove",     {24,20,6,255},  {9,7,2,255},   {145,125,80,255},  {240,210,120,255}, {255,235,150,255}, {100,190,170,255}, "~\"",{"#%","%#","##"}, "\"Yt", "}|)", AIR_SPORES },
  { "Midnight Abyss",  {8,8,22,255},   {1,1,5,255},   {85,95,150,255},   {150,170,255,255}, {170,190,255,255}, {80,90,220,255},   "--", {"::","##",".:"}, ".:'",  "|'.", AIR_SNOW },
};
#define THEME_COUNT ((int)(sizeof THEMES / sizeof THEMES[0]))
#endif
