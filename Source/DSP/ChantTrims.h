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
    static constexpr float kOverNotes[kNotes] = { -4.5f, -3.4f, -2.1f, 0.2f, 0.8f, 1.4f };
    static constexpr float kDb[][3] = {
        { -0.6f, -0.7f, -0.7f },     // Resu
        { 0.3f, 0.1f, -0.8f },     // Domi
        { 2.1f, 0.1f, -1.0f },     // Incar
        { -0.5f, -0.7f, -0.4f },     // Lumi
        { -1.9f, -0.7f, -1.8f },     // Glori
        { 2.2f, -1.1f, -0.9f },     // Victo
        { -0.4f, -0.7f, -0.8f },     // Magni
        { -1.1f, -1.2f, -0.1f },     // Regna
        { 2.1f, 1.7f, -1.0f },     // Omni
        { -0.4f, -0.4f, -0.2f },     // Fortu
        { 4.0f, 0.9f, -1.4f },     // Exul
        { -1.4f, -1.4f, 0.0f },     // Credo
        { 3.5f, -1.2f, 0.0f },     // Sanctu
        { 1.1f, 0.7f, -0.9f },     // Hosa
        { -1.1f, -1.3f, 0.8f },     // Lauda
        { -1.5f, -0.1f, -1.0f },     // Stella
        { -2.3f, -1.1f, -1.7f },     // Caeli
        { -0.2f, 0.7f, -1.6f },     // Alle
        { -1.5f, -0.9f, -0.9f },     // Bene
        { -0.7f, -1.6f, -1.0f },     // Salve
        { -0.5f, -1.0f, -1.4f },     // Mise
        { -1.9f, 0.4f, -1.3f },     // Dies
        { -0.9f, 0.1f, -1.8f },     // Irae
        { -0.2f, -1.1f, -1.6f },     // Lacri
        { 0.2f, -0.5f, -1.4f },     // Morti
        { -1.1f, -0.1f, -0.6f },     // Tene
        { 2.4f, 0.3f, -0.1f },     // Noctu
        { -1.6f, -1.4f, -0.0f },     // Libe
        { -1.8f, -0.6f, -0.5f },     // Kyri
        { 0.6f, 0.6f, -0.8f },     // Agnu
        { 0.4f, -0.3f, -1.7f },     // Pace
        { 0.3f, 1.2f, -0.2f },     // Aeter
        { 0.6f, -1.0f, -1.2f },     // Requi
        { -0.3f, 0.1f, -0.6f },     // Dona
        { -0.1f, 0.7f, -1.1f },     // Ave
        { 1.1f, 0.9f, -1.6f },     // Amen
        { -0.9f, -0.9f, -0.9f },     // Rex
        { 0.1f, 0.1f, 0.1f },     // Lux
        { 0.2f, 0.2f, 0.2f },     // Pax
        { 0.3f, 0.3f, 0.3f },     // Nox
        { -0.9f, -0.9f, -0.9f },     // Vox
        { -0.1f, -0.1f, -0.1f },     // Crux
        { -0.6f, -0.6f, -0.6f },     // Sol
        { -0.1f, -0.1f, -0.1f },     // Mors
        { -0.4f, -0.4f, -0.4f },     // Cor
        { -0.6f, -0.6f, -0.6f },     // Sanc
        { -1.8f, -1.8f, -1.8f },     // Glo
        { 0.9f, 0.9f, 0.9f },     // Dom
    };
};

} // namespace jousimies::dsp
