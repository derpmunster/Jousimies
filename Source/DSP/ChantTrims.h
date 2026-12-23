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
    static constexpr float kOverNotes[kNotes] = { -14.2f, -11.8f, -9.1f, -7.1f, -5.1f, -1.5f };
    static constexpr float kDb[][3] = {
        { 0.8f, 1.3f, -0.4f },     // Resu
        { 1.1f, 0.9f, 0.9f },     // Domi
        { 2.3f, 2.6f, 0.8f },     // Incar
        { -0.5f, -0.2f, 0.6f },     // Lumi
        { -0.2f, 0.4f, 0.6f },     // Glori
        { 1.3f, 0.7f, 1.0f },     // Victo
        { 0.7f, 2.0f, -0.1f },     // Magni
        { 2.0f, 1.5f, 1.4f },     // Regna
        { 2.3f, 3.1f, 0.1f },     // Omni
        { 1.1f, 1.6f, 0.4f },     // Fortu
        { 1.8f, 1.0f, 0.2f },     // Exul
        { 0.4f, 0.5f, 1.5f },     // Credo
        { 1.9f, 0.8f, 1.7f },     // Sanctu
        { 2.5f, 3.3f, 1.0f },     // Hosa
        { 1.5f, -0.1f, 2.4f },     // Lauda
        { 0.6f, 0.5f, 2.2f },     // Stella
        { -0.1f, 1.1f, 1.0f },     // Caeli
        { 1.8f, 2.1f, 1.9f },     // Alle
        { 1.1f, 1.0f, 1.9f },     // Bene
        { 2.0f, 1.2f, 2.1f },     // Salve
        { 0.5f, 0.7f, 2.1f },     // Mise
        { -0.2f, 0.7f, 1.7f },     // Dies
        { -0.1f, 2.9f, 1.2f },     // Irae
        { 1.2f, 2.5f, 1.3f },     // Lacri
        { 0.8f, 1.3f, 2.2f },     // Morti
        { 1.6f, 1.6f, 2.4f },     // Tene
        { 1.6f, 1.2f, 1.8f },     // Noctu
        { 0.0f, 0.6f, 2.1f },     // Libe
        { 0.0f, 0.7f, 0.2f },     // Kyri
        { 2.1f, 3.1f, 0.6f },     // Agnu
        { 1.2f, 2.2f, 1.6f },     // Pace
        { 1.8f, 3.4f, 0.4f },     // Aeter
        { 1.0f, 1.2f, 1.6f },     // Requi
        { 1.4f, 1.4f, 3.2f },     // Dona
        { 1.3f, 2.9f, 1.6f },     // Ave
        { 1.8f, 3.6f, 0.9f },     // Amen
        { 0.4f, 0.4f, 0.4f },     // Rex
        { -0.3f, -0.3f, -0.3f },     // Lux
        { 1.8f, 1.8f, 1.8f },     // Pax
        { 1.1f, 1.1f, 1.1f },     // Nox
        { 0.6f, 0.6f, 0.6f },     // Vox
        { 0.4f, 0.4f, 0.4f },     // Crux
        { -0.0f, -0.0f, -0.0f },     // Sol
        { 1.7f, 1.7f, 1.7f },     // Mors
        { 0.5f, 0.5f, 0.5f },     // Cor
        { 1.7f, 1.7f, 1.7f },     // Sanc
        { 0.7f, 0.7f, 0.7f },     // Glo
        { 1.1f, 1.1f, 1.1f },     // Dom
        { 1.4f, 1.6f, 1.8f },     // Torrak
        { 1.0f, -0.2f, 1.8f },     // Vihkar
        { 1.3f, 0.9f, 1.5f },     // Skarro
        { 0.7f, 0.8f, 1.3f },     // Rekkor
        { 2.2f, 1.8f, 1.9f },     // Tahkur
        { 1.0f, 0.2f, 1.2f },     // Murrok
        { 1.6f, 0.7f, 1.4f },     // Verrak
        { 1.7f, 1.1f, 1.9f },     // Kettor
        { 1.6f, 0.5f, 1.0f },     // Raskor
        { 0.8f, 1.4f, 0.5f },     // Tsarrik
        { 1.7f, 0.7f, 0.6f },     // Jahkur
        { 1.5f, 0.8f, 1.6f },     // Sõrrak
        { 0.8f, -0.2f, 1.1f },     // Hurrok
        { 1.0f, 1.5f, 0.3f },     // Kõrrun
        { 1.7f, 0.4f, 1.3f },     // Nahkor
        { 3.6f, 2.3f, 2.3f },     // Äkkär
        { 3.0f, 2.2f, 2.3f },     // Iskor
        { 2.5f, 0.4f, 1.9f },     // Uhkor
        { 0.6f, 0.2f, -0.0f },     // Tyrrek
        { 1.7f, 0.6f, 2.5f },     // Hõrkan
        { 2.4f, 0.8f, 1.8f },     // Kauhtor
        { 1.1f, 1.2f, 0.7f },     // Särrök
        { 2.1f, 0.5f, 2.4f },     // Louhkan
        { 2.2f, 0.2f, 2.6f },     // Drohkan
        { 1.0f, -0.3f, 2.1f },     // Sielva
        { 1.5f, 0.9f, -0.1f },     // Aurrin
        { 0.7f, 1.1f, 2.7f },     // Nievra
        { 1.4f, 0.6f, 1.8f },     // Näiro
        { 0.2f, 1.2f, 1.0f },     // Yllen
        { 1.5f, 0.2f, 1.5f },     // Väirel
        { 1.0f, -1.2f, 2.0f },     // Sõina
        { 0.3f, -0.6f, 1.2f },     // Meiru
        { 1.3f, -0.1f, 1.6f },     // Vierno
        { 1.2f, -0.9f, 1.2f },     // Kaivre
        { 0.9f, 1.1f, 0.8f },     // Öirin
        { 0.5f, -1.4f, 0.8f },     // Tuivor
        { 1.4f, 1.4f, 1.4f },     // Rahk
        { 0.3f, 0.3f, 0.3f },     // Korr
        { 1.1f, 1.1f, 1.1f },     // Ruohk
        { 0.5f, 0.5f, 0.5f },     // Veihk
        { -0.1f, -0.1f, -0.1f },     // Tsirr
        { 0.2f, 0.2f, 0.2f },     // Murr
        { 0.7f, 0.7f, 0.7f },     // Rõkk
        { 1.0f, 1.0f, 1.0f },     // Nesk
        { -0.9f, -0.9f, -0.9f },     // Hyrr
        { 0.9f, 0.9f, 0.9f },     // Järk
        { 0.6f, 0.6f, 0.6f },     // Šarr
        { 1.4f, 1.4f, 1.4f },     // Čahk
        { 0.2f, 0.2f, 0.2f },     // Ah
        { -0.7f, -0.7f, -0.7f },     // Eh
        { -1.2f, -1.2f, -1.2f },     // Ee
        { -0.5f, -0.5f, -0.5f },     // Oh
        { -1.3f, -1.3f, -1.3f },     // Oo
    };
};

} // namespace jousimies::dsp
