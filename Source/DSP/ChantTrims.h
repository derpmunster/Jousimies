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
    static constexpr float kOverNotes[kNotes] = { -6.1f, -4.4f, -3.1f, -1.2f, -0.2f, 2.0f };
    static constexpr float kDb[][3] = {
        { 0.1f, -0.4f, 0.9f },     // Resu
        { 1.0f, 1.7f, 0.6f },     // Domi
        { 1.3f, 1.2f, 0.6f },     // Incar
        { -0.1f, 0.8f, -0.5f },     // Lumi
        { -0.8f, -0.1f, -1.0f },     // Glori
        { -0.3f, -1.3f, 0.8f },     // Victo
        { -0.1f, 1.8f, -2.2f },     // Magni
        { 1.2f, -0.5f, 1.3f },     // Regna
        { 1.2f, 2.0f, -1.1f },     // Omni
        { 2.1f, 1.9f, 0.9f },     // Fortu
        { 0.0f, -2.2f, 1.0f },     // Exul
        { -0.4f, -1.3f, 2.2f },     // Credo
        { 2.0f, 0.9f, 1.6f },     // Sanctu
        { 0.7f, 1.5f, -0.0f },     // Hosa
        { 1.2f, -0.0f, 1.7f },     // Lauda
        { -0.7f, -1.9f, 2.4f },     // Stella
        { -1.8f, -1.4f, 0.1f },     // Caeli
        { -0.1f, 1.4f, -0.7f },     // Alle
        { -0.5f, -0.3f, 0.4f },     // Bene
        { 1.5f, 1.0f, 0.4f },     // Salve
        { -0.4f, 0.0f, 0.7f },     // Mise
        { -1.3f, 0.2f, -0.3f },     // Dies
        { -1.2f, 0.5f, -0.6f },     // Irae
        { 1.3f, 2.4f, 1.0f },     // Lacri
        { 2.0f, 1.4f, 2.0f },     // Morti
        { 0.3f, 0.3f, 1.5f },     // Tene
        { 2.4f, 1.1f, 2.4f },     // Noctu
        { -1.4f, -1.1f, -0.5f },     // Libe
        { -1.3f, -0.6f, 0.4f },     // Kyri
        { 2.0f, 2.5f, 2.7f },     // Agnu
        { 1.1f, 1.9f, 0.9f },     // Pace
        { -0.2f, 1.7f, -2.1f },     // Aeter
        { 0.1f, -0.4f, 1.1f },     // Requi
        { 1.2f, 1.4f, 2.6f },     // Dona
        { 0.7f, 1.7f, 0.3f },     // Ave
        { 1.0f, 2.6f, -0.9f },     // Amen
        { -1.4f, -1.4f, -1.4f },     // Rex
        { 0.0f, 0.0f, 0.0f },     // Lux
        { 1.2f, 1.2f, 1.2f },     // Pax
        { 1.6f, 1.6f, 1.6f },     // Nox
        { 0.7f, 0.7f, 0.7f },     // Vox
        { 1.6f, 1.6f, 1.6f },     // Crux
        { 0.1f, 0.1f, 0.1f },     // Sol
        { 2.1f, 2.1f, 2.1f },     // Mors
        { 0.5f, 0.5f, 0.5f },     // Cor
        { 1.2f, 1.2f, 1.2f },     // Sanc
        { 0.1f, 0.1f, 0.1f },     // Glo
        { 1.3f, 1.3f, 1.3f },     // Dom
        { 1.8f, 1.3f, 1.7f },     // Torrak
        { 0.6f, -1.5f, 1.4f },     // Vihkar
        { 1.4f, 0.7f, 0.9f },     // Skarro
        { 0.4f, -1.2f, 1.3f },     // Rekkor
        { 2.2f, 1.9f, 1.7f },     // Tahkur
        { 2.5f, 2.3f, 2.0f },     // Murrok
        { 1.0f, -0.2f, 1.7f },     // Verrak
        { -0.0f, -1.0f, 1.2f },     // Kettor
        { 1.2f, 0.3f, 0.8f },     // Raskor
        { 0.2f, 0.7f, -1.7f },     // Tsarrik
        { 2.0f, 1.3f, 1.3f },     // Jahkur
        { 1.6f, 1.1f, 2.1f },     // Sõrrak
        { 1.9f, 1.4f, 1.0f },     // Hurrok
        { 0.9f, 0.8f, 1.7f },     // Kõrrun
        { 2.1f, 0.7f, 1.3f },     // Nahkor
        { 1.2f, 0.8f, 0.1f },     // Äkkär
        { 0.5f, -0.3f, 1.6f },     // Iskor
        { 2.9f, 1.3f, 1.7f },     // Uhkor
        { -0.8f, -0.8f, -1.5f },     // Tyrrek
        { 2.1f, 0.1f, 2.8f },     // Hõrkan
        { 3.0f, 0.7f, 2.0f },     // Kauhtor
        { -0.5f, -0.7f, -1.6f },     // Särrök
        { 3.1f, 0.8f, 3.1f },     // Louhkan
        { 3.2f, 0.7f, 3.2f },     // Drohkan
        { -0.3f, -3.2f, 1.9f },     // Sielva
        { 0.3f, -0.6f, -2.0f },     // Aurrin
        { -0.9f, -1.5f, 1.7f },     // Nievra
        { 1.0f, -0.5f, 1.8f },     // Näiro
        { -1.2f, 0.2f, -1.5f },     // Yllen
        { 0.0f, -0.3f, -0.3f },     // Väirel
        { 1.3f, -1.9f, 2.3f },     // Sõina
        { 0.1f, -2.7f, 2.0f },     // Meiru
        { 0.2f, -1.9f, 2.2f },     // Vierno
        { 0.2f, -0.3f, -1.3f },     // Kaivre
        { 0.8f, -0.5f, 0.8f },     // Öirin
        { 1.1f, -0.6f, 0.7f },     // Tuivor
        { 1.5f, 1.5f, 1.5f },     // Rahk
        { -0.1f, -0.1f, -0.1f },     // Korr
        { 1.6f, 1.6f, 1.6f },     // Ruohk
        { -1.6f, -1.6f, -1.6f },     // Veihk
        { -2.9f, -2.9f, -2.9f },     // Tsirr
        { 1.7f, 1.7f, 1.7f },     // Murr
        { 0.3f, 0.3f, 0.3f },     // Rõkk
        { -1.0f, -1.0f, -1.0f },     // Nesk
        { -0.9f, -0.9f, -0.9f },     // Hyrr
        { -0.1f, -0.1f, -0.1f },     // Järk
        { -0.1f, -0.1f, -0.1f },     // Šarr
        { 0.7f, 0.7f, 0.7f },     // Čahk
    };
};

} // namespace jousimies::dsp
