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
    static constexpr float kOverNotes[kNotes] = { -4.4f, -2.4f, -1.1f, 0.3f, 0.9f, 3.3f };
    static constexpr float kDb[][3] = {
        { 0.9f, 1.8f, 2.1f },     // Resu
        { 0.3f, 1.9f, 1.5f },     // Domi
        { 2.3f, 3.6f, 2.0f },     // Incar
        { -0.5f, 1.0f, 1.8f },     // Lumi
        { -1.2f, 1.1f, 0.2f },     // Glori
        { 0.4f, 0.4f, 1.4f },     // Victo
        { 0.2f, 3.1f, -0.6f },     // Magni
        { 1.3f, 2.3f, 2.5f },     // Regna
        { 0.7f, 3.5f, -0.0f },     // Omni
        { 2.3f, 4.7f, 2.4f },     // Fortu
        { 1.3f, 0.7f, 2.1f },     // Exul
        { -0.4f, 0.1f, 2.6f },     // Credo
        { 2.5f, 1.1f, 2.7f },     // Sanctu
        { 1.7f, 3.2f, 1.9f },     // Hosa
        { 1.3f, -0.2f, 3.5f },     // Lauda
        { -1.1f, -0.2f, 3.5f },     // Stella
        { -1.7f, 0.2f, 0.9f },     // Caeli
        { 0.6f, 3.8f, 1.5f },     // Alle
        { -0.2f, 0.7f, 2.0f },     // Bene
        { 1.7f, 1.7f, 1.6f },     // Salve
        { -0.3f, 1.4f, 3.6f },     // Mise
        { -1.5f, 1.4f, 1.7f },     // Dies
        { -1.2f, 1.5f, 1.3f },     // Irae
        { 0.8f, 3.4f, 2.6f },     // Lacri
        { 1.4f, 1.4f, 2.4f },     // Morti
        { 0.3f, 2.6f, 2.5f },     // Tene
        { 2.6f, 1.2f, 4.0f },     // Noctu
        { -0.7f, -0.0f, 2.9f },     // Libe
        { -1.0f, 0.3f, 1.7f },     // Kyri
        { 1.9f, 4.3f, 3.1f },     // Agnu
        { 0.7f, 3.7f, 3.0f },     // Pace
        { 0.7f, 4.6f, -0.9f },     // Aeter
        { -0.5f, 1.5f, 2.0f },     // Requi
        { 0.9f, 2.4f, 3.9f },     // Dona
        { 0.9f, 3.5f, 1.8f },     // Ave
        { 0.6f, 3.2f, -0.2f },     // Amen
        { -0.5f, -0.5f, -0.5f },     // Rex
        { 0.8f, 0.8f, 0.8f },     // Lux
        { 2.0f, 2.0f, 2.0f },     // Pax
        { 2.3f, 2.3f, 2.3f },     // Nox
        { 1.1f, 1.1f, 1.1f },     // Vox
        { 1.4f, 1.4f, 1.4f },     // Crux
        { 0.6f, 0.6f, 0.6f },     // Sol
        { 1.6f, 1.6f, 1.6f },     // Mors
        { 1.4f, 1.4f, 1.4f },     // Cor
        { 2.3f, 2.3f, 2.3f },     // Sanc
        { 1.3f, 1.3f, 1.3f },     // Glo
        { 1.2f, 1.2f, 1.2f },     // Dom
        { 2.2f, 2.3f, 2.7f },     // Torrak
        { 1.0f, -0.9f, 4.1f },     // Vihkar
        { 1.6f, 1.0f, 2.5f },     // Skarro
        { 0.8f, 0.4f, 2.7f },     // Rekkor
        { 3.6f, 2.8f, 3.8f },     // Tahkur
        { 2.0f, 2.4f, 2.5f },     // Murrok
        { 0.8f, 1.3f, 3.3f },     // Verrak
        { 1.1f, 0.3f, 3.7f },     // Kettor
        { 2.3f, 0.7f, 2.7f },     // Raskor
        { 0.9f, 2.2f, 0.5f },     // Tsarrik
        { 2.6f, 2.5f, 2.9f },     // Jahkur
        { 1.7f, 1.7f, 2.7f },     // Sõrrak
        { 2.2f, 2.4f, 3.0f },     // Hurrok
        { 0.4f, 1.6f, 1.7f },     // Kõrrun
        { 2.2f, 2.4f, 2.3f },     // Nahkor
        { 2.0f, 2.5f, 3.2f },     // Äkkär
        { 2.7f, 1.5f, 2.7f },     // Iskor
        { 3.1f, 3.1f, 3.3f },     // Uhkor
        { -0.4f, 0.5f, -0.8f },     // Tyrrek
        { 2.1f, 0.6f, 4.1f },     // Hõrkan
        { 3.1f, 1.2f, 2.8f },     // Kauhtor
        { -0.0f, 1.0f, -0.3f },     // Särrök
        { 3.4f, 0.5f, 4.1f },     // Louhkan
        { 3.5f, 1.9f, 5.6f },     // Drohkan
        { 0.3f, -2.6f, 2.7f },     // Sielva
        { 0.6f, 0.2f, 0.2f },     // Aurrin
        { -1.0f, -0.3f, 3.9f },     // Nievra
        { 0.6f, -0.7f, 2.4f },     // Näiro
        { -0.7f, 2.3f, 0.3f },     // Yllen
        { 0.0f, -0.6f, 0.4f },     // Väirel
        { 1.6f, -1.3f, 4.3f },     // Sõina
        { 0.6f, -1.2f, 4.1f },     // Meiru
        { 0.2f, -1.0f, 2.7f },     // Vierno
        { 0.4f, -0.3f, 1.1f },     // Kaivre
        { 0.5f, 0.0f, 1.3f },     // Öirin
        { 0.7f, -0.8f, 2.1f },     // Tuivor
        { 1.8f, 1.8f, 1.8f },     // Rahk
        { 0.2f, 0.2f, 0.2f },     // Korr
        { 1.7f, 1.7f, 1.7f },     // Ruohk
        { -1.0f, -1.0f, -1.0f },     // Veihk
        { -0.6f, -0.6f, -0.6f },     // Tsirr
        { 1.4f, 1.4f, 1.4f },     // Murr
        { 1.1f, 1.1f, 1.1f },     // Rõkk
        { 0.3f, 0.3f, 0.3f },     // Nesk
        { -0.2f, -0.2f, -0.2f },     // Hyrr
        { 0.3f, 0.3f, 0.3f },     // Järk
        { 0.8f, 0.8f, 0.8f },     // Šarr
        { 1.6f, 1.6f, 1.6f },     // Čahk
    };
};

} // namespace jousimies::dsp
