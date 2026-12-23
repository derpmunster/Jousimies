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
    static constexpr float kOverNotes[kNotes] = { -9.5f, -9.6f, -9.4f, -5.9f, -3.9f, -2.9f };
    static constexpr float kDb[][3] = {
        { 0.1f, -0.7f, 4.8f },     // Resu
        { -0.9f, 5.2f, -2.5f },     // Domi
        { 0.3f, 1.4f, 3.1f },     // Incar
        { -0.3f, 4.3f, -2.4f },     // Lumi
        { -0.6f, 3.3f, -3.1f },     // Glori
        { -0.3f, -1.0f, 4.9f },     // Victo
        { -1.3f, 1.7f, -2.4f },     // Magni
        { -0.9f, -0.4f, 1.2f },     // Regna
        { 1.3f, 6.5f, -2.1f },     // Omni
        { 3.0f, 5.9f, 5.6f },     // Fortu
        { 1.3f, 1.3f, 4.0f },     // Exul
        { -0.5f, -0.6f, 5.2f },     // Credo
        { 3.9f, 3.0f, 3.7f },     // Sanctu
        { 2.9f, 6.2f, 1.4f },     // Hosa
        { 0.5f, 1.2f, 2.5f },     // Lauda
        { -2.3f, -1.8f, -0.4f },     // Stella
        { -3.5f, -0.9f, -0.9f },     // Caeli
        { -0.8f, 4.2f, -1.8f },     // Alle
        { -2.0f, -0.2f, -0.9f },     // Bene
        { -0.8f, 1.8f, -0.3f },     // Salve
        { -2.6f, -2.0f, -1.9f },     // Mise
        { -4.0f, -2.9f, -0.3f },     // Dies
        { -0.7f, -1.4f, -2.7f },     // Irae
        { -1.1f, 1.7f, -1.6f },     // Lacri
        { -1.3f, 4.9f, -1.4f },     // Morti
        { -1.2f, -2.0f, -0.9f },     // Tene
        { 3.5f, 3.7f, 3.3f },     // Noctu
        { -2.7f, -1.9f, -1.2f },     // Libe
        { -2.2f, -2.5f, -3.1f },     // Kyri
        { 2.5f, 4.2f, 3.8f },     // Agnu
        { 0.8f, 3.9f, -1.5f },     // Pace
        { -1.1f, 0.2f, -0.5f },     // Aeter
        { -2.1f, -0.8f, -2.2f },     // Requi
        { 1.2f, 4.5f, 1.8f },     // Dona
        { -0.3f, 2.3f, -3.3f },     // Ave
        { 0.2f, 3.6f, -1.0f },     // Amen
        { -2.0f, -2.0f, -2.0f },     // Rex
        { 4.7f, 4.7f, 4.7f },     // Lux
        { 2.7f, 2.7f, 2.7f },     // Pax
        { 4.6f, 4.6f, 4.6f },     // Nox
        { 5.7f, 5.7f, 5.7f },     // Vox
        { 5.0f, 5.0f, 5.0f },     // Crux
        { 3.9f, 3.9f, 3.9f },     // Sol
        { 3.9f, 3.9f, 3.9f },     // Mors
        { 4.3f, 4.3f, 4.3f },     // Cor
        { 3.4f, 3.4f, 3.4f },     // Sanc
        { 4.2f, 4.2f, 4.2f },     // Glo
        { 5.0f, 5.0f, 5.0f },     // Dom
        { 1.3f, 3.3f, 2.5f },     // Torrak
        { -0.9f, -3.2f, 1.8f },     // Vihkar
        { 1.1f, 2.4f, 3.9f },     // Skarro
        { -0.9f, -1.0f, 4.0f },     // Rekkor
        { 3.6f, 0.5f, 5.8f },     // Tahkur
        { 2.4f, 3.8f, 5.9f },     // Murrok
        { -1.2f, -2.1f, 0.3f },     // Verrak
        { 0.7f, -1.4f, 4.5f },     // Kettor
        { 0.8f, 3.5f, 3.7f },     // Raskor
        { -1.8f, 3.0f, -2.9f },     // Tsarrik
        { 3.5f, -0.3f, 4.0f },     // Jahkur
        { 1.6f, 5.2f, 2.6f },     // Sõrrak
        { 3.4f, 4.8f, 2.8f },     // Hurrok
        { 1.7f, 3.6f, 4.9f },     // Kõrrun
        { 3.2f, 0.0f, 4.2f },     // Nahkor
        { 0.1f, 1.0f, -0.8f },     // Äkkär
        { 1.8f, 0.1f, 3.5f },     // Iskor
        { 4.7f, 6.6f, 5.0f },     // Uhkor
        { -1.1f, 0.0f, -0.8f },     // Tyrrek
        { 0.6f, 4.2f, 2.0f },     // Hõrkan
        { 2.3f, 0.9f, 4.4f },     // Kauhtor
        { -0.7f, 2.7f, 2.2f },     // Särrök
        { 1.5f, 2.8f, 4.0f },     // Louhkan
        { 3.2f, 4.2f, 4.2f },     // Drohkan
        { -0.4f, -2.5f, 0.8f },     // Sielva
        { -0.4f, 1.5f, -0.8f },     // Aurrin
        { -1.2f, -1.0f, 0.8f },     // Nievra
        { -0.9f, -0.7f, 4.7f },     // Näiro
        { -0.9f, 2.2f, -0.1f },     // Yllen
        { -1.8f, -1.4f, -1.0f },     // Väirel
        { 0.8f, 1.3f, 0.8f },     // Sõina
        { -1.3f, -2.4f, 3.3f },     // Meiru
        { -1.0f, -1.5f, 4.4f },     // Vierno
        { -0.5f, 1.7f, -0.8f },     // Kaivre
        { -1.4f, 0.9f, -1.3f },     // Öirin
        { 3.4f, 4.5f, 4.4f },     // Tuivor
        { 1.9f, 1.9f, 1.9f },     // Rahk
        { 4.0f, 4.0f, 4.0f },     // Korr
        { 5.1f, 5.1f, 5.1f },     // Ruohk
        { -3.2f, -3.2f, -3.2f },     // Veihk
        { -3.2f, -3.2f, -3.2f },     // Tsirr
        { 4.7f, 4.7f, 4.7f },     // Murr
        { 2.8f, 2.8f, 2.8f },     // Rõkk
        { 0.6f, 0.6f, 0.6f },     // Nesk
        { -0.7f, -0.7f, -0.7f },     // Hyrr
        { 0.7f, 0.7f, 0.7f },     // Järk
        { 1.6f, 1.6f, 1.6f },     // Šarr
        { 0.2f, 0.2f, 0.2f },     // Čahk
    };
};

} // namespace jousimies::dsp
