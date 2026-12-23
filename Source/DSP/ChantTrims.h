/*
  ==============================================================================
    Jousimies - ChantTrims.h

    How much louder (in dB) every chant of Chants.h has to be sung for all of them
    to be equally loud: the whole chant, its first syllable alone, its second one
    alone, and what the height of the note adds. An open vowel is louder than a
    narrow one, and a word with a long L than one that is cut short by a K.

    Written by tools/bench/chant_trims.py. Do not edit by hand.
  ==============================================================================
*/
#pragma once

namespace jousimies::dsp
{

struct ChantTrims
{
    static constexpr int   kNotes = 6, kFrom = 40, kStep = 8;             // a figure for every eighth semitone
    static constexpr float kOverNotes[kNotes] = { -4.7f, -2.9f, -1.8f, 0.7f, 1.0f, 3.6f };
    static constexpr float kDb[][3] = {
        { 0.2f, 1.1f, 1.4f },     // Resu
        { 0.4f, 1.5f, 1.7f },     // Domi
        { 2.3f, 3.9f, 2.0f },     // Incar
        { -0.2f, 1.0f, 1.1f },     // Lumi
        { -1.6f, 0.2f, -0.4f },     // Glori
        { 0.4f, 0.4f, 1.7f },     // Victo
        { 0.1f, 2.9f, -0.8f },     // Magni
        { 1.1f, 1.9f, 2.3f },     // Regna
        { 0.6f, 3.3f, -0.1f },     // Omni
        { 3.0f, 4.6f, 2.6f },     // Fortu
        { 0.8f, 0.5f, 3.1f },     // Exul
        { -1.1f, -0.1f, 3.3f },     // Credo
        { 2.5f, 1.2f, 2.8f },     // Sanctu
        { 1.7f, 3.3f, 1.5f },     // Hosa
        { 1.0f, -0.3f, 3.4f },     // Lauda
        { -1.9f, -1.0f, 3.4f },     // Stella
        { -2.4f, 0.2f, 0.9f },     // Caeli
        { 0.4f, 3.6f, 1.4f },     // Alle
        { -0.6f, 0.6f, 2.2f },     // Bene
        { 2.0f, 1.0f, 1.8f },     // Salve
        { -1.2f, 1.5f, 3.0f },     // Mise
        { -1.9f, 0.0f, 1.4f },     // Dies
        { -1.4f, 1.0f, 0.8f },     // Irae
        { 0.6f, 3.1f, 2.0f },     // Lacri
        { 1.2f, 1.8f, 1.9f },     // Morti
        { 0.1f, 1.9f, 2.9f },     // Tene
        { 2.4f, 1.7f, 4.1f },     // Noctu
        { -1.6f, -0.2f, 2.2f },     // Libe
        { -1.6f, 0.4f, 1.6f },     // Kyri
        { 1.7f, 4.3f, 3.0f },     // Agnu
        { 0.4f, 3.3f, 2.6f },     // Pace
        { 0.8f, 4.4f, -1.6f },     // Aeter
        { -1.6f, 1.4f, 1.7f },     // Requi
        { 1.0f, 2.2f, 3.8f },     // Dona
        { 0.8f, 3.7f, 1.7f },     // Ave
        { 0.2f, 3.0f, -0.5f },     // Amen
        { -0.6f, -0.6f, -0.6f },     // Rex
        { 0.9f, 0.9f, 0.9f },     // Lux
        { 1.7f, 1.7f, 1.7f },     // Pax
        { 2.2f, 2.2f, 2.2f },     // Nox
        { 1.2f, 1.2f, 1.2f },     // Vox
        { 1.2f, 1.2f, 1.2f },     // Crux
        { 0.4f, 0.4f, 0.4f },     // Sol
        { 1.5f, 1.5f, 1.5f },     // Mors
        { 1.2f, 1.2f, 1.2f },     // Cor
        { 2.2f, 2.2f, 2.2f },     // Sanc
        { 1.0f, 1.0f, 1.0f },     // Glo
        { 1.1f, 1.1f, 1.1f },     // Dom
        { 2.1f, 1.7f, 2.8f },     // Torrak
        { 0.9f, -1.7f, 3.7f },     // Vihkar
        { 1.0f, 2.1f, 2.3f },     // Skarro
        { 0.5f, -0.1f, 2.9f },     // Rekkor
        { 3.3f, 2.6f, 3.3f },     // Tahkur
        { 2.2f, 2.1f, 2.5f },     // Murrok
        { 1.1f, 1.0f, 3.5f },     // Verrak
        { 0.3f, 0.1f, 3.5f },     // Kettor
        { 2.3f, 0.7f, 2.5f },     // Raskor
        { 0.6f, 2.3f, -0.1f },     // Tsarrik
        { 2.7f, 2.0f, 3.0f },     // Jahkur
        { 1.2f, 2.1f, 2.3f },     // Sõrrak
        { 2.1f, 2.1f, 3.2f },     // Hurrok
        { 0.2f, 1.0f, 1.2f },     // Kõrrun
        { 2.4f, 1.5f, 2.4f },     // Nahkor
        { 1.9f, 2.4f, 3.0f },     // Äkkär
        { 1.7f, 1.5f, 2.8f },     // Iskor
        { 3.3f, 2.7f, 3.3f },     // Uhkor
        { -0.3f, 0.2f, -0.7f },     // Tyrrek
        { 1.9f, 0.2f, 4.0f },     // Hõrkan
        { 3.1f, 1.1f, 3.6f },     // Kauhtor
        { -0.9f, 1.5f, -1.0f },     // Särrök
        { 3.0f, 0.8f, 4.2f },     // Louhkan
        { 3.7f, 1.9f, 5.4f },     // Drohkan
        { -0.2f, -2.7f, 3.0f },     // Sielva
        { 0.4f, 0.1f, -0.3f },     // Aurrin
        { -1.4f, -0.4f, 3.5f },     // Nievra
        { 0.5f, -0.6f, 2.8f },     // Näiro
        { -1.1f, 1.9f, 0.1f },     // Yllen
        { -0.4f, -0.8f, -0.1f },     // Väirel
        { 1.1f, -1.5f, 4.0f },     // Sõina
        { 0.4f, -2.4f, 3.5f },     // Meiru
        { -0.1f, -1.1f, 2.4f },     // Vierno
        { 0.2f, -0.6f, 0.5f },     // Kaivre
        { 0.2f, -0.3f, 0.8f },     // Öirin
        { 1.1f, -0.5f, 2.1f },     // Tuivor
        { 1.2f, 1.2f, 1.2f },     // Rahk
        { 0.6f, 0.6f, 0.6f },     // Korr
        { 1.2f, 1.2f, 1.2f },     // Ruohk
        { -1.9f, -1.9f, -1.9f },     // Veihk
        { -2.1f, -2.1f, -2.1f },     // Tsirr
        { 1.4f, 1.4f, 1.4f },     // Murr
        { 1.1f, 1.1f, 1.1f },     // Rõkk
        { 0.0f, 0.0f, 0.0f },     // Nesk
        { -0.5f, -0.5f, -0.5f },     // Hyrr
        { 0.5f, 0.5f, 0.5f },     // Järk
        { 0.4f, 0.4f, 0.4f },     // Šarr
        { 1.5f, 1.5f, 1.5f },     // Čahk
    };
};

} // namespace jousimies::dsp
