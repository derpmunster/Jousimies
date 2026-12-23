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
    static constexpr float kOverNotes[kNotes] = { -3.5f, -2.5f, -2.6f, -1.7f, -0.4f, 1.3f };
    static constexpr float kDb[][3] = {
        { -0.4f, 2.6f, 1.7f },     // Resu
        { 0.6f, 2.1f, 0.8f },     // Domi
        { 3.2f, 2.8f, 2.0f },     // Incar
        { 0.2f, 4.0f, 0.6f },     // Lumi
        { 0.4f, 3.4f, 1.3f },     // Glori
        { 0.7f, 0.0f, 2.9f },     // Victo
        { 0.0f, 2.6f, 1.6f },     // Magni
        { 0.4f, 2.6f, 3.2f },     // Regna
        { 2.0f, 2.6f, 2.3f },     // Omni
        { 1.7f, 0.8f, 3.1f },     // Fortu
        { 2.2f, 2.3f, 0.7f },     // Exul
        { -0.1f, 2.3f, 3.1f },     // Credo
        { 3.1f, 1.7f, 3.8f },     // Sanctu
        { 1.1f, 4.9f, 1.5f },     // Hosa
        { 0.6f, 0.7f, 2.2f },     // Lauda
        { -0.1f, 2.2f, 3.1f },     // Stella
        { -0.4f, 2.4f, 1.5f },     // Caeli
        { 0.1f, 5.1f, 1.0f },     // Alle
        { 0.7f, 1.2f, 2.7f },     // Bene
        { 1.1f, 0.7f, 1.7f },     // Salve
        { -0.2f, 2.0f, 1.9f },     // Mise
        { -1.3f, 2.6f, 0.5f },     // Dies
        { 0.6f, 3.0f, -0.4f },     // Irae
        { 0.9f, 3.3f, 1.4f },     // Lacri
        { 0.2f, 2.8f, 1.8f },     // Morti
        { 0.7f, 2.0f, 2.2f },     // Tene
        { 1.9f, 0.5f, 2.6f },     // Noctu
        { -0.1f, 1.3f, 1.7f },     // Libe
        { -0.3f, 1.3f, -0.6f },     // Kyri
        { 1.1f, 5.1f, 1.1f },     // Agnu
        { 0.6f, 3.8f, 1.5f },     // Pace
        { 0.7f, 3.9f, 1.7f },     // Aeter
        { 0.6f, 2.5f, 0.9f },     // Requi
        { 1.1f, 2.1f, 4.1f },     // Dona
        { 0.0f, 5.1f, 1.0f },     // Ave
        { 1.0f, 5.6f, 0.2f },     // Amen
        { -0.1f, -0.1f, -0.1f },     // Rex
        { 2.7f, 2.7f, 2.7f },     // Lux
        { 2.8f, 2.8f, 2.8f },     // Pax
        { 2.0f, 2.0f, 2.0f },     // Nox
        { 2.1f, 2.1f, 2.1f },     // Vox
        { 1.5f, 1.5f, 1.5f },     // Crux
        { 2.3f, 2.3f, 2.3f },     // Sol
        { 1.7f, 1.7f, 1.7f },     // Mors
        { 0.8f, 0.8f, 0.8f },     // Cor
        { 2.6f, 2.6f, 2.6f },     // Sanc
        { 2.1f, 2.1f, 2.1f },     // Glo
        { 2.5f, 2.5f, 2.5f },     // Dom
        { 0.6f, 3.5f, 0.6f },     // Torrak
        { 1.0f, 1.4f, 2.1f },     // Vihkar
        { 0.9f, 2.7f, 1.7f },     // Skarro
        { 0.1f, 1.7f, 2.1f },     // Rekkor
        { 1.6f, 0.7f, 1.9f },     // Tahkur
        { 0.6f, 3.8f, 2.1f },     // Murrok
        { 0.6f, 2.5f, 1.9f },     // Verrak
        { 1.2f, 1.3f, 3.4f },     // Kettor
        { 2.8f, 1.3f, 2.8f },     // Raskor
        { 0.4f, 2.6f, 0.4f },     // Tsarrik
        { 1.9f, 1.9f, 1.9f },     // Jahkur
        { 0.9f, 2.5f, 2.0f },     // Sõrrak
        { 0.9f, 3.5f, 2.1f },     // Hurrok
        { 0.4f, 2.2f, 0.9f },     // Kõrrun
        { 2.2f, 1.5f, 2.5f },     // Nahkor
        { 2.3f, 5.0f, 0.5f },     // Äkkär
        { 3.8f, 2.4f, 2.4f },     // Iskor
        { 3.8f, 4.4f, 2.4f },     // Uhkor
        { -0.1f, 2.9f, -0.1f },     // Tyrrek
        { 1.4f, 1.1f, 2.9f },     // Hõrkan
        { 2.0f, 0.9f, 1.9f },     // Kauhtor
        { -0.1f, 2.4f, 1.4f },     // Särrök
        { 1.5f, 0.9f, 3.5f },     // Louhkan
        { 2.3f, 2.3f, 3.4f },     // Drohkan
        { 0.1f, 0.5f, 2.5f },     // Sielva
        { 2.2f, 0.3f, 0.9f },     // Aurrin
        { -0.6f, 1.7f, 2.7f },     // Nievra
        { 0.3f, -1.0f, 3.0f },     // Näiro
        { 0.6f, 4.2f, 2.0f },     // Yllen
        { -0.2f, -0.6f, 0.1f },     // Väirel
        { 1.2f, 0.3f, 4.4f },     // Sõina
        { -0.2f, 0.2f, 2.7f },     // Meiru
        { 0.6f, -0.7f, 3.9f },     // Vierno
        { 0.7f, 0.0f, 1.2f },     // Kaivre
        { -0.4f, -0.4f, 0.0f },     // Öirin
        { 0.7f, -0.3f, 2.9f },     // Tuivor
        { 2.1f, 2.1f, 2.1f },     // Rahk
        { 2.0f, 2.0f, 2.0f },     // Korr
        { 1.2f, 1.2f, 1.2f },     // Ruohk
        { -0.0f, -0.0f, -0.0f },     // Veihk
        { 1.9f, 1.9f, 1.9f },     // Tsirr
        { 2.0f, 2.0f, 2.0f },     // Murr
        { 0.7f, 0.7f, 0.7f },     // Rõkk
        { 2.1f, 2.1f, 2.1f },     // Nesk
        { 1.5f, 1.5f, 1.5f },     // Hyrr
        { 0.5f, 0.5f, 0.5f },     // Järk
        { 1.6f, 1.6f, 1.6f },     // Šarr
        { 2.5f, 2.5f, 2.5f },     // Čahk
    };
};

} // namespace jousimies::dsp
