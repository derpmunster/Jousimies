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
    static constexpr float kOverNotes[kNotes] = { -1.8f, -1.8f, -0.7f, -1.1f, -0.1f, 0.2f };
    static constexpr float kDb[][3] = {
        { -0.4f, -1.0f, -0.8f },     // Resu
        { 0.2f, 0.5f, -0.9f },     // Domi
        { 1.7f, -1.3f, 0.4f },     // Incar
        { -0.6f, -0.0f, -0.9f },     // Lumi
        { -1.0f, -0.4f, -1.0f },     // Glori
        { 2.0f, -0.2f, 0.7f },     // Victo
        { 0.1f, 0.8f, -1.0f },     // Magni
        { -0.9f, -1.2f, 0.8f },     // Regna
        { 0.3f, 0.3f, -0.5f },     // Omni
        { 1.4f, -0.4f, -0.6f },     // Fortu
        { 1.6f, -0.3f, -0.3f },     // Exul
        { -0.8f, -0.5f, 1.1f },     // Credo
        { 2.1f, 0.6f, -0.2f },     // Sanctu
        { 0.3f, 0.2f, 0.5f },     // Hosa
        { 0.9f, 0.4f, 0.4f },     // Lauda
        { -1.2f, -0.6f, 0.2f },     // Stella
        { -1.4f, -0.4f, -1.0f },     // Caeli
        { -1.1f, 0.3f, -1.7f },     // Alle
        { -1.3f, 0.1f, -1.2f },     // Bene
        { 0.8f, 0.2f, -0.6f },     // Salve
        { -0.4f, -0.6f, -1.1f },     // Mise
        { -2.0f, -0.7f, -1.0f },     // Dies
        { -2.1f, -0.2f, -1.8f },     // Irae
        { 0.7f, 0.2f, -0.8f },     // Lacri
        { 0.8f, -0.2f, -0.6f },     // Morti
        { -1.4f, -0.8f, -0.1f },     // Tene
        { 1.7f, 1.0f, -0.1f },     // Noctu
        { -1.6f, -0.6f, -0.6f },     // Libe
        { -1.4f, -0.7f, -1.8f },     // Kyri
        { -0.0f, -0.2f, 0.3f },     // Agnu
        { 0.8f, -0.6f, -0.5f },     // Pace
        { -0.1f, 0.2f, -0.9f },     // Aeter
        { 1.1f, -0.6f, -1.0f },     // Requi
        { 0.3f, 0.5f, -0.2f },     // Dona
        { -0.4f, 0.5f, -0.6f },     // Ave
        { -0.3f, 0.5f, -0.7f },     // Amen
        { -0.3f, -0.3f, -0.3f },     // Rex
        { 0.3f, 0.3f, 0.3f },     // Lux
        { 0.4f, 0.4f, 0.4f },     // Pax
        { 0.8f, 0.8f, 0.8f },     // Nox
        { 0.1f, 0.1f, 0.1f },     // Vox
        { 0.6f, 0.6f, 0.6f },     // Crux
        { -0.4f, -0.4f, -0.4f },     // Sol
        { 0.8f, 0.8f, 0.8f },     // Mors
        { 0.7f, 0.7f, 0.7f },     // Cor
        { 0.5f, 0.5f, 0.5f },     // Sanc
        { -0.9f, -0.9f, -0.9f },     // Glo
        { 1.1f, 1.1f, 1.1f },     // Dom
    };
};

} // namespace jousimies::dsp
