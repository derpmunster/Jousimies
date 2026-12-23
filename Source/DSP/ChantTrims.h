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
    static constexpr float kOverNotes[kNotes] = { -9.0f, -9.3f, -9.6f, -5.9f, -4.6f, -3.8f };
    static constexpr float kDb[][3] = {
        { -0.6f, -0.1f, 4.4f },     // Resu
        { -1.1f, 3.5f, -3.3f },     // Domi
        { -0.3f, -0.4f, 4.0f },     // Incar
        { -0.8f, 5.3f, -1.7f },     // Lumi
        { 0.2f, 5.0f, -3.0f },     // Glori
        { -0.3f, -1.4f, 4.2f },     // Victo
        { -1.1f, 1.7f, -3.7f },     // Magni
        { -1.4f, -1.0f, 1.6f },     // Regna
        { -0.2f, 5.5f, -3.5f },     // Omni
        { 3.6f, 5.0f, 4.4f },     // Fortu
        { 2.4f, 0.5f, 4.0f },     // Exul
        { -0.7f, -2.0f, 5.8f },     // Credo
        { 4.4f, 2.2f, 4.1f },     // Sanctu
        { 2.4f, 5.9f, 0.9f },     // Hosa
        { 0.0f, -0.1f, 0.7f },     // Lauda
        { -2.4f, -1.1f, -0.0f },     // Stella
        { -3.6f, -1.9f, -2.1f },     // Caeli
        { -0.6f, 4.4f, -1.5f },     // Alle
        { -2.7f, -0.2f, -1.2f },     // Bene
        { 0.3f, 2.8f, -1.6f },     // Salve
        { -2.2f, -1.9f, -1.9f },     // Mise
        { -3.2f, -2.8f, -1.2f },     // Dies
        { -0.9f, -1.6f, -2.6f },     // Irae
        { -1.4f, 2.5f, -4.0f },     // Lacri
        { -0.2f, 5.2f, -2.1f },     // Morti
        { -2.1f, -1.4f, -2.2f },     // Tene
        { 3.7f, 4.1f, 4.1f },     // Noctu
        { -3.6f, -1.9f, -2.0f },     // Libe
        { -2.2f, -3.1f, -4.1f },     // Kyri
        { 2.6f, 4.4f, 4.1f },     // Agnu
        { -0.6f, 2.0f, -2.2f },     // Pace
        { -1.2f, -0.4f, -1.8f },     // Aeter
        { -2.5f, -0.3f, -2.7f },     // Requi
        { 0.7f, 5.0f, 1.9f },     // Dona
        { -0.3f, 3.6f, -1.4f },     // Ave
        { -0.0f, 2.6f, -1.5f },     // Amen
        { -1.3f, -1.3f, -1.3f },     // Rex
        { 5.0f, 5.0f, 5.0f },     // Lux
        { 1.7f, 1.7f, 1.7f },     // Pax
        { 4.6f, 4.6f, 4.6f },     // Nox
        { 4.5f, 4.5f, 4.5f },     // Vox
        { 5.0f, 5.0f, 5.0f },     // Crux
        { 3.9f, 3.9f, 3.9f },     // Sol
        { 3.7f, 3.7f, 3.7f },     // Mors
        { 4.1f, 4.1f, 4.1f },     // Cor
        { 1.9f, 1.9f, 1.9f },     // Sanc
        { 4.2f, 4.2f, 4.2f },     // Glo
        { 3.8f, 3.8f, 3.8f },     // Dom
        { 2.2f, 5.0f, 1.4f },     // Torrak
        { -0.3f, -3.7f, 0.7f },     // Vihkar
        { 1.5f, 0.8f, 4.3f },     // Skarro
        { -0.3f, -0.9f, 4.4f },     // Rekkor
        { 4.4f, 1.6f, 4.4f },     // Tahkur
        { 3.2f, 4.3f, 3.0f },     // Murrok
        { -1.3f, -1.2f, 1.5f },     // Verrak
        { -0.1f, -1.3f, 4.7f },     // Kettor
        { 2.5f, 2.0f, 3.3f },     // Raskor
        { -2.2f, 1.6f, -3.3f },     // Tsarrik
        { 3.1f, 0.6f, 5.6f },     // Jahkur
        { 0.9f, 3.9f, 0.7f },     // Sõrrak
        { 4.0f, 3.8f, 2.8f },     // Hurrok
        { 1.6f, 4.1f, 2.3f },     // Kõrrun
        { 2.2f, -0.8f, 4.0f },     // Nahkor
        { -0.8f, 2.1f, -1.4f },     // Äkkär
        { 1.4f, -0.1f, 4.6f },     // Iskor
        { 3.9f, 5.2f, 3.8f },     // Uhkor
        { -1.0f, 1.7f, -1.9f },     // Tyrrek
        { 0.9f, 2.3f, 2.1f },     // Hõrkan
        { 2.3f, 0.8f, 3.0f },     // Kauhtor
        { -0.9f, 0.5f, 0.7f },     // Särrök
        { 2.3f, 2.7f, 3.0f },     // Louhkan
        { 2.2f, 4.1f, 3.2f },     // Drohkan
        { -2.4f, -1.1f, 0.7f },     // Sielva
        { -0.6f, 2.2f, -2.7f },     // Aurrin
        { -3.1f, -1.6f, 0.1f },     // Nievra
        { -1.6f, -0.3f, 3.3f },     // Näiro
        { -1.6f, 2.4f, -0.4f },     // Yllen
        { -2.6f, -1.8f, -1.6f },     // Väirel
        { 2.2f, 1.8f, 2.4f },     // Sõina
        { 0.0f, -3.5f, 4.7f },     // Meiru
        { 0.5f, -1.7f, 4.1f },     // Vierno
        { -1.2f, 0.5f, -3.4f },     // Kaivre
        { -1.9f, 2.3f, -0.6f },     // Öirin
        { 4.5f, 2.9f, 5.2f },     // Tuivor
        { 0.8f, 0.8f, 0.8f },     // Rahk
        { 3.8f, 3.8f, 3.8f },     // Korr
        { 3.9f, 3.9f, 3.9f },     // Ruohk
        { -3.3f, -3.3f, -3.3f },     // Veihk
        { -3.4f, -3.4f, -3.4f },     // Tsirr
        { 3.9f, 3.9f, 3.9f },     // Murr
        { 2.4f, 2.4f, 2.4f },     // Rõkk
        { -1.1f, -1.1f, -1.1f },     // Nesk
        { 0.1f, 0.1f, 0.1f },     // Hyrr
        { -0.1f, -0.1f, -0.1f },     // Järk
        { 0.5f, 0.5f, 0.5f },     // Šarr
        { -0.2f, -0.2f, -0.2f },     // Čahk
    };
};

} // namespace jousimies::dsp
