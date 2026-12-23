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
    static constexpr float kOverNotes[kNotes] = { -10.1f, -9.8f, -9.6f, -6.8f, -4.3f, -4.1f };
    static constexpr float kDb[][3] = {
        { 0.5f, 0.4f, 4.5f },     // Resu
        { -0.9f, 5.0f, -2.7f },     // Domi
        { 1.0f, 1.4f, 4.0f },     // Incar
        { -0.3f, 3.2f, -1.8f },     // Lumi
        { -0.6f, 3.2f, -2.3f },     // Glori
        { -0.1f, -0.7f, 4.3f },     // Victo
        { -0.5f, 2.6f, -1.1f },     // Magni
        { 0.2f, 0.4f, 1.9f },     // Regna
        { 1.2f, 6.2f, -1.8f },     // Omni
        { 1.4f, 5.2f, 5.5f },     // Fortu
        { 1.1f, 2.4f, 4.0f },     // Exul
        { -0.2f, 0.6f, 4.9f },     // Credo
        { 3.8f, 3.8f, 2.1f },     // Sanctu
        { 2.5f, 5.5f, 2.1f },     // Hosa
        { 1.5f, 1.9f, 2.9f },     // Lauda
        { -1.8f, 0.1f, 1.0f },     // Stella
        { -2.8f, 0.1f, -0.8f },     // Caeli
        { 0.3f, 4.8f, -0.3f },     // Alle
        { -0.6f, 0.7f, 0.4f },     // Bene
        { 0.2f, 2.4f, 1.1f },     // Salve
        { -2.2f, -1.2f, -0.4f },     // Mise
        { -3.5f, -2.4f, 1.6f },     // Dies
        { 0.1f, -0.8f, -1.2f },     // Irae
        { -0.2f, 2.2f, -0.7f },     // Lacri
        { -1.0f, 4.4f, -1.0f },     // Morti
        { -0.4f, -0.4f, 0.5f },     // Tene
        { 1.9f, 3.6f, 2.5f },     // Noctu
        { -2.3f, -1.7f, -0.1f },     // Libe
        { -2.0f, -2.0f, -2.1f },     // Kyri
        { 2.5f, 4.8f, 4.1f },     // Agnu
        { 1.9f, 4.6f, 0.1f },     // Pace
        { -0.2f, 1.6f, 1.1f },     // Aeter
        { -1.5f, 0.5f, -2.4f },     // Requi
        { 1.4f, 3.5f, 2.6f },     // Dona
        { 0.7f, 2.9f, -1.7f },     // Ave
        { 1.2f, 5.0f, 0.1f },     // Amen
        { -0.7f, -0.7f, -0.7f },     // Rex
        { 4.4f, 4.4f, 4.4f },     // Lux
        { 3.6f, 3.6f, 3.6f },     // Pax
        { 4.1f, 4.1f, 4.1f },     // Nox
        { 5.3f, 5.3f, 5.3f },     // Vox
        { 5.3f, 5.3f, 5.3f },     // Crux
        { 3.7f, 3.7f, 3.7f },     // Sol
        { 3.6f, 3.6f, 3.6f },     // Mors
        { 4.2f, 4.2f, 4.2f },     // Cor
        { 4.4f, 4.4f, 4.4f },     // Sanc
        { 4.0f, 4.0f, 4.0f },     // Glo
        { 4.6f, 4.6f, 4.6f },     // Dom
        { 1.5f, 3.0f, 4.2f },     // Torrak
        { 0.1f, -2.8f, 3.0f },     // Vihkar
        { 0.9f, 3.3f, 3.7f },     // Skarro
        { -0.2f, 0.3f, 4.1f },     // Rekkor
        { 3.0f, 1.4f, 5.2f },     // Tahkur
        { 1.2f, 3.6f, 4.8f },     // Murrok
        { -0.1f, -1.2f, 1.3f },     // Verrak
        { 1.1f, -0.1f, 4.4f },     // Kettor
        { 1.0f, 4.4f, 3.5f },     // Raskor
        { -0.8f, 4.2f, -2.4f },     // Tsarrik
        { 3.3f, 0.4f, 3.1f },     // Jahkur
        { 2.1f, 5.7f, 3.3f },     // Sõrrak
        { 2.0f, 4.4f, 3.4f },     // Hurrok
        { 1.8f, 4.0f, 5.4f },     // Kõrrun
        { 2.7f, 1.1f, 3.9f },     // Nahkor
        { 0.2f, 1.6f, -0.1f },     // Äkkär
        { 1.5f, 0.8f, 3.0f },     // Iskor
        { 3.5f, 5.9f, 4.4f },     // Uhkor
        { -0.4f, 1.0f, 0.7f },     // Tyrrek
        { 1.1f, 4.5f, 2.1f },     // Hõrkan
        { 1.8f, 1.4f, 4.7f },     // Kauhtor
        { -0.1f, 3.1f, 2.6f },     // Särrök
        { 2.1f, 2.5f, 4.9f },     // Louhkan
        { 2.5f, 3.9f, 5.0f },     // Drohkan
        { 0.6f, -1.1f, 1.6f },     // Sielva
        { 0.1f, 2.1f, -0.2f },     // Aurrin
        { -0.2f, -0.0f, 1.6f },     // Nievra
        { -0.8f, 0.1f, 4.4f },     // Näiro
        { -0.4f, 2.6f, 1.2f },     // Yllen
        { -1.4f, -0.3f, 0.2f },     // Väirel
        { 1.0f, 1.9f, 1.8f },     // Sõina
        { -1.1f, -0.8f, 2.7f },     // Meiru
        { -0.5f, -0.4f, 4.0f },     // Vierno
        { -0.0f, 2.2f, 0.6f },     // Kaivre
        { -0.9f, 1.5f, -0.7f },     // Öirin
        { 1.6f, 4.2f, 4.0f },     // Tuivor
        { 2.5f, 2.5f, 2.5f },     // Rahk
        { 3.6f, 3.6f, 3.6f },     // Korr
        { 4.1f, 4.1f, 4.1f },     // Ruohk
        { -2.1f, -2.1f, -2.1f },     // Veihk
        { -2.4f, -2.4f, -2.4f },     // Tsirr
        { 5.4f, 5.4f, 5.4f },     // Murr
        { 3.4f, 3.4f, 3.4f },     // Rõkk
        { 1.7f, 1.7f, 1.7f },     // Nesk
        { -0.0f, -0.0f, -0.0f },     // Hyrr
        { 1.4f, 1.4f, 1.4f },     // Järk
        { 2.4f, 2.4f, 2.4f },     // Šarr
        { 1.2f, 1.2f, 1.2f },     // Čahk
    };
};

} // namespace jousimies::dsp
