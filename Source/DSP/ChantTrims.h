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
    static constexpr float kOverNotes[kNotes] = { -10.9f, -10.7f, -11.7f, -8.2f, -5.1f, -4.6f };
    static constexpr float kDb[][3] = {
        { -1.7f, -1.0f, 5.4f },     // Resu
        { -1.5f, 3.5f, -2.0f },     // Domi
        { 1.0f, 0.5f, 2.8f },     // Incar
        { -1.2f, 5.0f, -1.5f },     // Lumi
        { -0.9f, 4.0f, -2.0f },     // Glori
        { -1.3f, -1.3f, 4.1f },     // Victo
        { -1.1f, 0.8f, -3.2f },     // Magni
        { -1.4f, -1.5f, 1.5f },     // Regna
        { -1.5f, 6.3f, -2.7f },     // Omni
        { 4.6f, 4.4f, 4.7f },     // Fortu
        { 2.0f, 1.4f, 4.5f },     // Exul
        { -2.0f, -2.0f, 4.8f },     // Credo
        { 4.1f, 3.0f, 4.9f },     // Sanctu
        { 2.4f, 5.8f, 1.6f },     // Hosa
        { 0.9f, 0.5f, 1.0f },     // Lauda
        { -1.8f, -1.5f, 0.7f },     // Stella
        { -2.7f, -1.9f, -1.8f },     // Caeli
        { -1.3f, 3.9f, -1.9f },     // Alle
        { -1.9f, -1.4f, -1.1f },     // Bene
        { -0.8f, 2.4f, -2.0f },     // Salve
        { -1.8f, -1.6f, -2.2f },     // Mise
        { -3.1f, -1.4f, -0.9f },     // Dies
        { -1.5f, -0.8f, -2.4f },     // Irae
        { -1.0f, 1.9f, -2.8f },     // Lacri
        { -0.7f, 5.1f, -2.4f },     // Morti
        { -1.6f, -1.3f, -1.2f },     // Tene
        { 4.4f, 5.1f, 5.2f },     // Noctu
        { -2.6f, -2.0f, -2.2f },     // Libe
        { -1.9f, -2.2f, -3.2f },     // Kyri
        { 3.7f, 3.9f, 4.7f },     // Agnu
        { -0.4f, 1.6f, -1.9f },     // Pace
        { -1.0f, -0.2f, -1.4f },     // Aeter
        { -2.2f, -0.6f, -2.7f },     // Requi
        { 1.5f, 4.4f, 1.5f },     // Dona
        { -0.8f, 3.1f, -1.6f },     // Ave
        { 0.2f, 3.4f, -1.5f },     // Amen
        { -1.2f, -1.2f, -1.2f },     // Rex
        { 5.3f, 5.3f, 5.3f },     // Lux
        { 3.1f, 3.1f, 3.1f },     // Pax
        { 4.2f, 4.2f, 4.2f },     // Nox
        { 4.7f, 4.7f, 4.7f },     // Vox
        { 4.8f, 4.8f, 4.8f },     // Crux
        { 3.6f, 3.6f, 3.6f },     // Sol
        { 3.8f, 3.8f, 3.8f },     // Mors
        { 4.2f, 4.2f, 4.2f },     // Cor
        { 2.4f, 2.4f, 2.4f },     // Sanc
        { 3.4f, 3.4f, 3.4f },     // Glo
        { 4.6f, 4.6f, 4.6f },     // Dom
    };
};

} // namespace jousimies::dsp
