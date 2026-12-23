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
    static constexpr float kOverNotes[kNotes] = { -5.6f, -4.3f, -3.1f, -1.1f, -0.2f, -0.1f };
    static constexpr float kDb[][3] = {
        { -0.7f, -0.2f, -0.9f },     // Resu
        { 0.1f, -0.2f, 0.2f },     // Domi
        { 1.2f, 0.6f, 0.1f },     // Incar
        { -0.2f, 0.1f, 0.0f },     // Lumi
        { 0.6f, -0.7f, -0.5f },     // Glori
        { 0.2f, -1.2f, -0.8f },     // Victo
        { -0.2f, 0.4f, -0.7f },     // Magni
        { -1.2f, -0.4f, -0.9f },     // Regna
        { 1.9f, 1.3f, -0.9f },     // Omni
        { 0.3f, 0.1f, 0.1f },     // Fortu
        { 1.8f, 1.8f, -0.2f },     // Exul
        { -1.6f, -1.5f, 0.2f },     // Credo
        { 1.8f, -0.3f, 0.3f },     // Sanctu
        { 1.0f, 1.3f, -0.7f },     // Hosa
        { -1.0f, -0.8f, 0.1f },     // Lauda
        { -1.0f, -0.1f, -1.4f },     // Stella
        { -1.3f, -1.3f, -0.6f },     // Caeli
        { -0.5f, 0.6f, -1.5f },     // Alle
        { -1.1f, -0.6f, -0.7f },     // Bene
        { -0.7f, -0.6f, 0.1f },     // Salve
        { -0.4f, -0.2f, -0.3f },     // Mise
        { -0.7f, -0.2f, -0.4f },     // Dies
        { 1.4f, 0.6f, -1.3f },     // Irae
        { -0.4f, -0.2f, -0.9f },     // Lacri
        { 0.5f, 0.8f, 0.1f },     // Morti
        { -0.9f, -0.7f, -0.6f },     // Tene
        { 1.0f, -0.0f, 0.4f },     // Noctu
        { -1.0f, -1.2f, 0.2f },     // Libe
        { 0.0f, -0.1f, -0.5f },     // Kyri
        { -0.0f, 0.7f, 1.6f },     // Agnu
        { -0.3f, 0.4f, -0.3f },     // Pace
        { -0.1f, 0.7f, -0.3f },     // Aeter
        { 0.2f, -0.3f, -1.5f },     // Requi
        { -0.1f, -0.2f, -0.2f },     // Dona
        { 0.3f, 0.1f, -0.4f },     // Ave
        { 0.7f, 1.1f, -0.6f },     // Amen
        { -0.1f, -0.1f, -0.1f },     // Rex
        { -0.3f, -0.3f, -0.3f },     // Lux
        { 0.1f, 0.1f, 0.1f },     // Pax
        { -0.1f, -0.1f, -0.1f },     // Nox
        { 0.6f, 0.6f, 0.6f },     // Vox
        { 0.5f, 0.5f, 0.5f },     // Crux
        { -0.0f, -0.0f, -0.0f },     // Sol
        { 0.6f, 0.6f, 0.6f },     // Mors
        { 0.3f, 0.3f, 0.3f },     // Cor
        { -0.5f, -0.5f, -0.5f },     // Sanc
        { -0.5f, -0.5f, -0.5f },     // Glo
        { 1.0f, 1.0f, 1.0f },     // Dom
    };
};

} // namespace jousimies::dsp
