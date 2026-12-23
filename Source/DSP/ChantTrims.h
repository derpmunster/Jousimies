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
    static constexpr float kOverNotes[kNotes] = { -4.7f, -3.1f, -2.5f, -0.3f, 0.2f, 2.4f };
    static constexpr float kDb[][3] = {
        { -0.3f, 2.3f, 3.6f },     // Resu
        { 0.0f, 3.0f, 1.0f },     // Domi
        { 2.6f, 2.2f, 1.9f },     // Incar
        { 0.5f, 3.1f, 1.1f },     // Lumi
        { 0.0f, 3.9f, 0.4f },     // Glori
        { 0.9f, 0.6f, 2.2f },     // Victo
        { 0.1f, 3.0f, 0.9f },     // Magni
        { 0.6f, 2.4f, 2.8f },     // Regna
        { 2.6f, 3.3f, 0.9f },     // Omni
        { 0.9f, 2.4f, 3.5f },     // Fortu
        { 2.6f, 2.5f, 2.3f },     // Exul
        { 0.0f, 0.2f, 2.8f },     // Credo
        { 4.1f, 2.0f, 2.7f },     // Sanctu
        { 2.1f, 3.6f, 3.3f },     // Hosa
        { 2.1f, 0.8f, 3.6f },     // Lauda
        { -0.8f, 1.6f, 4.4f },     // Stella
        { -0.7f, 1.7f, 1.8f },     // Caeli
        { -0.5f, 5.0f, 1.0f },     // Alle
        { 0.2f, 0.7f, 2.4f },     // Bene
        { 2.0f, 2.8f, 0.8f },     // Salve
        { 0.6f, 1.4f, 2.2f },     // Mise
        { -1.9f, 0.7f, -0.3f },     // Dies
        { 3.2f, 2.0f, 1.3f },     // Irae
        { 0.2f, 2.9f, 0.9f },     // Lacri
        { 0.4f, 1.8f, 1.9f },     // Morti
        { -0.3f, 0.3f, 1.2f },     // Tene
        { 2.5f, 1.5f, 2.9f },     // Noctu
        { -0.8f, 0.4f, 1.8f },     // Libe
        { 1.0f, 2.9f, 0.5f },     // Kyri
        { 0.6f, 5.0f, 1.5f },     // Agnu
        { 1.1f, 3.4f, 1.6f },     // Pace
        { 0.2f, 3.8f, 0.1f },     // Aeter
        { 0.2f, 2.0f, 1.2f },     // Requi
        { 0.7f, 3.4f, 3.0f },     // Dona
        { 0.5f, 6.2f, 1.7f },     // Ave
        { 1.2f, 4.4f, 0.6f },     // Amen
        { 0.7f, 0.7f, 0.7f },     // Rex
        { 2.0f, 2.0f, 2.0f },     // Lux
        { 3.2f, 3.2f, 3.2f },     // Pax
        { 2.1f, 2.1f, 2.1f },     // Nox
        { 1.4f, 1.4f, 1.4f },     // Vox
        { 1.8f, 1.8f, 1.8f },     // Crux
        { 2.1f, 2.1f, 2.1f },     // Sol
        { 2.1f, 2.1f, 2.1f },     // Mors
        { 1.3f, 1.3f, 1.3f },     // Cor
        { 3.2f, 3.2f, 3.2f },     // Sanc
        { 2.7f, 2.7f, 2.7f },     // Glo
        { 2.5f, 2.5f, 2.5f },     // Dom
        { -0.3f, 4.1f, 1.1f },     // Torrak
        { 1.4f, 1.1f, 4.0f },     // Vihkar
        { 0.9f, 3.8f, 3.4f },     // Skarro
        { -0.2f, 1.8f, 2.4f },     // Rekkor
        { 2.1f, 3.3f, 1.7f },     // Tahkur
        { 2.0f, 1.6f, 1.8f },     // Murrok
        { -0.0f, 1.4f, 1.3f },     // Verrak
        { -0.3f, 3.9f, 2.4f },     // Kettor
        { 2.4f, 2.2f, 1.3f },     // Raskor
        { 0.2f, 3.2f, -1.0f },     // Tsarrik
        { 2.6f, 3.4f, 1.3f },     // Jahkur
        { 0.2f, 2.7f, 2.8f },     // Sõrrak
        { 1.3f, 2.1f, 1.5f },     // Hurrok
        { 0.2f, 1.6f, 1.1f },     // Kõrrun
        { 2.1f, 2.6f, 2.0f },     // Nahkor
        { 2.0f, 5.3f, 2.4f },     // Äkkär
        { 3.4f, 1.9f, 2.0f },     // Iskor
        { 3.4f, 4.3f, 1.7f },     // Uhkor
        { -0.1f, 1.2f, -0.5f },     // Tyrrek
        { 0.8f, 2.1f, 2.8f },     // Hõrkan
        { 2.0f, -0.3f, 2.4f },     // Kauhtor
        { -0.0f, 3.5f, -0.9f },     // Särrök
        { 3.5f, 1.2f, 4.5f },     // Louhkan
        { 1.9f, 3.9f, 1.9f },     // Drohkan
        { 1.5f, -0.3f, 3.5f },     // Sielva
        { 1.6f, 2.2f, 0.3f },     // Aurrin
        { 1.0f, 0.8f, 3.9f },     // Nievra
        { -0.2f, 0.4f, 1.4f },     // Näiro
        { -0.3f, 3.8f, 1.4f },     // Yllen
        { -0.7f, 1.0f, -0.2f },     // Väirel
        { 1.3f, -0.0f, 3.4f },     // Sõina
        { 0.3f, -1.0f, 2.7f },     // Meiru
        { -0.1f, 0.6f, 2.9f },     // Vierno
        { 0.8f, 0.3f, 0.6f },     // Kaivre
        { -1.0f, 0.2f, 1.4f },     // Öirin
        { 0.2f, 1.4f, 2.5f },     // Tuivor
        { 2.2f, 2.2f, 2.2f },     // Rahk
        { 2.0f, 2.0f, 2.0f },     // Korr
        { 1.9f, 1.9f, 1.9f },     // Ruohk
        { -0.9f, -0.9f, -0.9f },     // Veihk
        { 0.2f, 0.2f, 0.2f },     // Tsirr
        { 1.1f, 1.1f, 1.1f },     // Murr
        { 1.0f, 1.0f, 1.0f },     // Rõkk
        { 1.2f, 1.2f, 1.2f },     // Nesk
        { 0.8f, 0.8f, 0.8f },     // Hyrr
        { 1.7f, 1.7f, 1.7f },     // Järk
        { 2.5f, 2.5f, 2.5f },     // Šarr
        { 3.0f, 3.0f, 3.0f },     // Čahk
    };
};

} // namespace jousimies::dsp
