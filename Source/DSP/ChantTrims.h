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
    static constexpr float kOverNotes[kNotes] = { -14.7f, -11.7f, -9.7f, -8.6f, -5.8f, -3.2f };
    static constexpr float kDb[][3] = {
        { 1.3f, 2.1f, 1.1f },     // Resu
        { 0.6f, 1.8f, 1.9f },     // Domi
        { 1.9f, 2.8f, 2.1f },     // Incar
        { -0.8f, 0.9f, 1.2f },     // Lumi
        { -0.6f, 0.4f, 0.9f },     // Glori
        { 1.3f, 1.3f, 1.5f },     // Victo
        { 0.3f, 2.9f, 0.6f },     // Magni
        { 1.4f, 2.2f, 1.3f },     // Regna
        { 1.5f, 2.4f, 1.3f },     // Omni
        { 1.5f, 2.5f, 1.7f },     // Fortu
        { 3.2f, 1.7f, 1.2f },     // Exul
        { -0.0f, 1.5f, 2.0f },     // Credo
        { 1.7f, 1.0f, 2.3f },     // Sanctu
        { 2.0f, 3.7f, 1.5f },     // Hosa
        { 1.3f, 0.4f, 2.7f },     // Lauda
        { 0.1f, 1.5f, 2.3f },     // Stella
        { -0.1f, 1.5f, 2.0f },     // Caeli
        { 1.4f, 2.8f, 2.2f },     // Alle
        { 0.8f, 2.2f, 2.5f },     // Bene
        { 1.3f, 1.2f, 2.4f },     // Salve
        { 1.3f, 2.2f, 3.2f },     // Mise
        { -0.8f, 1.4f, 2.5f },     // Dies
        { -0.1f, 2.7f, 2.2f },     // Irae
        { 1.5f, 2.4f, 2.6f },     // Lacri
        { 1.1f, 0.9f, 2.4f },     // Morti
        { 1.1f, 2.4f, 2.7f },     // Tene
        { 2.3f, 1.1f, 3.2f },     // Noctu
        { -0.2f, 1.4f, 2.3f },     // Libe
        { 0.3f, 1.3f, 1.8f },     // Kyri
        { 0.8f, 3.7f, 1.6f },     // Agnu
        { 1.8f, 2.7f, 2.9f },     // Pace
        { 1.9f, 3.5f, 0.8f },     // Aeter
        { 1.2f, 2.2f, 2.2f },     // Requi
        { 0.8f, 1.7f, 3.1f },     // Dona
        { 1.6f, 3.0f, 2.6f },     // Ave
        { 1.9f, 3.6f, 1.6f },     // Amen
        { 1.2f, 1.2f, 1.2f },     // Rex
        { 0.4f, 0.4f, 0.4f },     // Lux
        { 1.9f, 1.9f, 1.9f },     // Pax
        { 1.4f, 1.4f, 1.4f },     // Nox
        { 0.7f, 0.7f, 0.7f },     // Vox
        { 1.1f, 1.1f, 1.1f },     // Crux
        { -0.2f, -0.2f, -0.2f },     // Sol
        { 1.3f, 1.3f, 1.3f },     // Mors
        { 1.0f, 1.0f, 1.0f },     // Cor
        { 1.3f, 1.3f, 1.3f },     // Sanc
        { 1.0f, 1.0f, 1.0f },     // Glo
        { 1.2f, 1.2f, 1.2f },     // Dom
        { 1.7f, 1.6f, 2.5f },     // Torrak
        { 2.1f, 0.1f, 2.3f },     // Vihkar
        { 1.1f, 1.6f, 1.5f },     // Skarro
        { 1.6f, 1.3f, 2.0f },     // Rekkor
        { 2.9f, 1.6f, 2.4f },     // Tahkur
        { 1.0f, 1.4f, 1.3f },     // Murrok
        { 1.1f, 1.6f, 1.7f },     // Verrak
        { 2.4f, 1.8f, 2.9f },     // Kettor
        { 1.9f, 1.0f, 1.6f },     // Raskor
        { 0.4f, 1.1f, 0.3f },     // Tsarrik
        { 2.3f, 1.4f, 2.0f },     // Jahkur
        { 1.1f, 2.3f, 1.8f },     // Sõrrak
        { 0.9f, 1.1f, 1.8f },     // Hurrok
        { 0.4f, 1.5f, 0.1f },     // Kõrrun
        { 2.4f, 0.9f, 2.0f },     // Nahkor
        { 3.7f, 2.5f, 2.8f },     // Äkkär
        { 3.8f, 3.0f, 2.2f },     // Iskor
        { 3.6f, 2.0f, 2.2f },     // Uhkor
        { 0.4f, 0.9f, 0.7f },     // Tyrrek
        { 1.5f, 0.6f, 2.4f },     // Hõrkan
        { 2.0f, 1.1f, 2.2f },     // Kauhtor
        { 0.7f, 0.6f, 1.3f },     // Särrök
        { 1.6f, 0.5f, 2.4f },     // Louhkan
        { 2.3f, 0.4f, 2.8f },     // Drohkan
        { 0.9f, 0.3f, 2.6f },     // Sielva
        { 0.0f, 0.4f, 0.2f },     // Aurrin
        { 0.4f, 1.7f, 3.1f },     // Nievra
        { 0.6f, 0.2f, 2.3f },     // Näiro
        { -0.1f, 3.0f, 1.1f },     // Yllen
        { 0.4f, 0.0f, 1.7f },     // Väirel
        { 1.0f, -0.7f, 2.7f },     // Sõina
        { -0.3f, 0.0f, 2.0f },     // Meiru
        { 1.0f, 1.0f, 2.1f },     // Vierno
        { 0.6f, -0.2f, 2.2f },     // Kaivre
        { -0.0f, 0.8f, 1.2f },     // Öirin
        { 0.8f, -0.6f, 1.9f },     // Tuivor
        { 1.1f, 1.1f, 1.1f },     // Rahk
        { 0.4f, 0.4f, 0.4f },     // Korr
        { 1.5f, 1.5f, 1.5f },     // Ruohk
        { 0.6f, 0.6f, 0.6f },     // Veihk
        { 0.5f, 0.5f, 0.5f },     // Tsirr
        { 0.5f, 0.5f, 0.5f },     // Murr
        { 1.0f, 1.0f, 1.0f },     // Rõkk
        { 1.5f, 1.5f, 1.5f },     // Nesk
        { 0.2f, 0.2f, 0.2f },     // Hyrr
        { 0.9f, 0.9f, 0.9f },     // Järk
        { 0.9f, 0.9f, 0.9f },     // Šarr
        { 1.6f, 1.6f, 1.6f },     // Čahk
        { -0.7f, -0.7f, -0.7f },     // Ah
        { -0.8f, -0.8f, -0.8f },     // Eh
        { -0.8f, -0.8f, -0.8f },     // Ee
        { -0.8f, -0.8f, -0.8f },     // Oh
        { -1.1f, -1.1f, -1.1f },     // Oo
    };
};

} // namespace jousimies::dsp
