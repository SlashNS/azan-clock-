// Azan recordings that the clock can fetch over the internet. They belong to their muezzins and are
// not part of this program: the clock downloads one only when you choose it, for listening at home.
#include "app.h"
#define R "https://raw.githubusercontent.com/abodehq/Athan-MP3/master/Sounds/"
const catalog_t CATALOG[] = {
    {"Fajr azan, Malik Shaibah", R "Athan%20Al-fajer%20-%20Malek%20chebae.mp3", 250, 2008922, true},
    {"Makkah, Masjid al-Haram", R "Athan%20Makkah.mp3", 203, 405632, false},
    {"Mishary Rashid Alafasy", R "Athan%20Mishary%20Alafasi.mp3", 241, 1930973, false},
    {"Abdul Basit Abdus-Samad", R "Athan%20Abed%20Albase6.mp3", 201, 403584, false},
    {"Muhammad Siddiq al-Minshawi", R "Athan%20Mohammad%20Almenshawy.mp3", 252, 503264, false},
    {"Muhammad Rifat", R "Athan%20Mohammad%20Ref3at.mp3", 204, 407680, false},
    {"Nasser al-Qatami", R "Athan%20Nasser%20Alqatami.mp3", 139, 1119975, false},
    {"Ibrahim al-Arkani", R "Athan%20Ibrahim%20Al-Arkani.mp3", 241, 1931182, false},
    {"Majed al-Hamathani", R "Athan%20Majed%20Al-hamathani.mp3", 226, 1814571, false},
    {"Mansour az-Zahrani", R "Athan%20Mansoor%20Az-Zahrani.mp3", 191, 1532448, false},
    {"Hamad Daghriri", R "Athan%20Hamad%20Deghreri.mp3", 161, 1295675, false},
    {"Hamdan al-Maliki", R "Athan%20Hamdan%20Almalki.mp3", 267, 4269539, false},
    {"Ahmad Nuaina", R "Athan%20Ahmad%20Nuyne3.mp3", 210, 422016, false},
    {"Suhaib Khatba", R "Athan%20Suhaib%20Khatba.mp3", 183, 733312, false},
};
const int CATALOG_COUNT = sizeof CATALOG / sizeof *CATALOG;
