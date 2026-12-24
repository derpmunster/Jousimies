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
    static constexpr float kOverNotes[kNotes] = { -14.7f, -11.7f, -9.6f, -8.6f, -5.9f, -3.2f };
    static constexpr float kDb[][3] = {
        { 1.4f, 2.0f, 0.4f },     // Resu
        { 0.7f, 1.9f, 1.7f },     // Domi
        { 2.0f, 3.1f, 1.2f },     // Incar
        { -0.1f, 0.8f, 1.3f },     // Lumi
        { -0.1f, 0.7f, 1.1f },     // Glori
        { 1.5f, 1.8f, 1.3f },     // Victo
        { 0.7f, 2.9f, 0.6f },     // Magni
        { 1.1f, 2.3f, 1.9f },     // Regna
        { 1.7f, 2.4f, 1.3f },     // Omni
        { 1.8f, 2.0f, 1.5f },     // Fortu
        { 2.8f, 1.6f, 0.9f },     // Exul
        { 0.8f, 1.3f, 2.9f },     // Credo
        { 1.6f, 1.0f, 2.0f },     // Sanctu
        { 2.5f, 3.6f, 1.5f },     // Hosa
        { 1.3f, 0.7f, 2.2f },     // Lauda
        { 0.1f, 1.6f, 2.5f },     // Stella
        { 0.2f, 1.5f, 2.0f },     // Caeli
        { 1.8f, 2.7f, 2.1f },     // Alle
        { 1.3f, 1.9f, 2.7f },     // Bene
        { 1.6f, 0.8f, 2.7f },     // Salve
        { 1.0f, 1.9f, 3.1f },     // Mise
        { -1.0f, 1.5f, 2.3f },     // Dies
        { 1.0f, 2.6f, 1.3f },     // Irae
        { 1.8f, 2.2f, 1.9f },     // Lacri
        { 1.8f, 0.8f, 3.5f },     // Morti
        { 1.4f, 2.6f, 3.1f },     // Tene
        { 2.5f, 1.2f, 2.8f },     // Noctu
        { 0.4f, 1.6f, 2.7f },     // Libe
        { 0.5f, 1.7f, 1.5f },     // Kyri
        { 1.4f, 3.7f, 1.8f },     // Agnu
        { 1.9f, 2.3f, 2.9f },     // Pace
        { 2.0f, 4.0f, 0.4f },     // Aeter
        { 1.3f, 1.4f, 2.4f },     // Requi
        { 0.9f, 2.2f, 3.0f },     // Dona
        { 1.5f, 3.3f, 2.7f },     // Ave
        { 1.9f, 3.6f, 1.7f },     // Amen
        { 1.0f, 1.0f, 1.0f },     // Rex
        { 0.7f, 0.7f, 0.7f },     // Lux
        { 1.5f, 1.5f, 1.5f },     // Pax
        { 1.4f, 1.4f, 1.4f },     // Nox
        { 1.0f, 1.0f, 1.0f },     // Vox
        { 1.0f, 1.0f, 1.0f },     // Crux
        { 0.2f, 0.2f, 0.2f },     // Sol
        { 1.5f, 1.5f, 1.5f },     // Mors
        { 0.9f, 0.9f, 0.9f },     // Cor
        { 1.0f, 1.0f, 1.0f },     // Sanc
        { 1.0f, 1.0f, 1.0f },     // Glo
        { 1.0f, 1.0f, 1.0f },     // Dom
        { 4.4f, 1.7f, 2.0f },     // Torrak
        { 2.1f, 0.3f, 2.0f },     // Vihkar
        { 3.6f, 1.8f, 1.2f },     // Skarro
        { 2.5f, 1.0f, 2.3f },     // Rekkor
        { 3.2f, 2.1f, 1.8f },     // Tahkur
        { 2.4f, 1.0f, 1.4f },     // Murrok
        { 3.6f, 1.6f, 1.3f },     // Verrak
        { 2.5f, 1.9f, 2.0f },     // Kettor
        { 2.2f, 1.4f, 1.4f },     // Raskor
        { 2.7f, 1.1f, 0.7f },     // Tsarrik
        { 2.5f, 1.3f, 1.9f },     // Jahkur
        { 3.5f, 1.8f, 1.2f },     // Sörräk
        { 3.6f, 0.9f, 0.9f },     // Hurrok
        { 3.4f, 2.0f, 0.9f },     // Körryn
        { 3.0f, 1.1f, 1.9f },     // Nahkor
        { 3.7f, 2.6f, 1.5f },     // Äkkär
        { 4.0f, 2.6f, 1.8f },     // Iskor
        { 4.4f, 1.2f, 1.9f },     // Uhkor
        { 2.3f, 1.3f, 0.8f },     // Tyrrek
        { 2.3f, 1.1f, 2.2f },     // Hörkän
        { 3.0f, 1.3f, 1.9f },     // Kauhtor
        { 3.4f, 0.8f, 0.9f },     // Särrök
        { 2.2f, 0.7f, 2.7f },     // Louhkan
        { 2.8f, 0.4f, 2.8f },     // Drohkan
        { 0.3f, -1.2f, 2.4f },     // Sielva
        { 1.3f, 0.4f, 0.3f },     // Aurrin
        { -1.3f, 0.0f, 2.8f },     // Nievra
        { 0.5f, -0.0f, 1.8f },     // Näirö
        { 0.4f, 3.0f, 1.2f },     // Yllen
        { 0.5f, -0.1f, 1.1f },     // Väirel
        { 1.4f, 0.1f, 2.9f },     // Söinä
        { 0.1f, 0.1f, 1.6f },     // Meiru
        { 1.1f, -0.6f, 2.1f },     // Vierno
        { 1.3f, -0.1f, 2.1f },     // Kaivre
        { 0.4f, 1.3f, 0.8f },     // Öirin
        { 1.8f, -0.6f, 1.0f },     // Tuivor
        { 1.2f, 1.2f, 1.2f },     // Rahk
        { 0.5f, 0.5f, 0.5f },     // Korr
        { 0.9f, 0.9f, 0.9f },     // Ruohk
        { 0.8f, 0.8f, 0.8f },     // Veihk
        { 0.1f, 0.1f, 0.1f },     // Tsirr
        { 0.8f, 0.8f, 0.8f },     // Murr
        { 0.8f, 0.8f, 0.8f },     // Rökk
        { 1.4f, 1.4f, 1.4f },     // Nesk
        { 0.1f, 0.1f, 0.1f },     // Hyrr
        { 1.2f, 1.2f, 1.2f },     // Järk
        { 0.8f, 0.8f, 0.8f },     // Šarr
        { 1.6f, 1.6f, 1.6f },     // Čahk
        { -0.7f, -0.7f, -0.7f },     // Ah
        { -0.8f, -0.8f, -0.8f },     // Eh
        { -0.8f, -0.8f, -0.8f },     // Ee
        { -0.7f, -0.7f, -0.7f },     // Oh
        { -1.1f, -1.1f, -1.1f },     // Oo
    };
};

} // namespace jousimies::dsp
