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
    static constexpr float kOverNotes[kNotes] = { -5.2f, -4.3f, -3.0f, -0.9f, 0.0f, 0.2f };
    static constexpr float kDb[][3] = {
        { -0.7f, 0.2f, -0.8f },     // Resu
        { 0.6f, 0.8f, -0.6f },     // Domi
        { 1.1f, 1.3f, 0.3f },     // Incar
        { -0.3f, 0.1f, 0.0f },     // Lumi
        { 0.1f, -0.4f, -0.7f },     // Glori
        { 0.8f, -0.4f, 0.1f },     // Victo
        { -0.1f, 0.3f, 0.6f },     // Magni
        { -0.7f, -0.2f, 0.6f },     // Regna
        { 1.5f, 0.7f, -0.3f },     // Omni
        { -0.3f, -0.4f, 1.0f },     // Fortu
        { 2.0f, 1.2f, -0.6f },     // Exul
        { -1.3f, -0.8f, 0.3f },     // Credo
        { 1.1f, 0.4f, 0.4f },     // Sanctu
        { 0.8f, 0.9f, -1.2f },     // Hosa
        { -0.5f, -0.5f, 1.0f },     // Lauda
        { -1.0f, 0.2f, -0.8f },     // Stella
        { -1.6f, -0.6f, -0.3f },     // Caeli
        { -0.5f, 1.1f, -1.6f },     // Alle
        { -1.2f, -0.4f, 0.1f },     // Bene
        { -0.6f, 0.2f, -0.9f },     // Salve
        { -0.0f, 0.2f, -0.3f },     // Mise
        { -0.7f, 0.0f, -1.0f },     // Dies
        { 1.2f, 1.0f, 0.0f },     // Irae
        { -0.9f, -0.4f, -0.2f },     // Lacri
        { -0.2f, 0.8f, -0.3f },     // Morti
        { -1.0f, -0.5f, -0.7f },     // Tene
        { 1.1f, 0.2f, 0.6f },     // Noctu
        { -1.3f, -0.1f, -0.2f },     // Libe
        { 0.7f, -0.0f, -0.6f },     // Kyri
        { -0.1f, 0.3f, 0.2f },     // Agnu
        { 0.3f, 0.5f, -1.0f },     // Pace
        { 0.4f, 0.7f, -0.6f },     // Aeter
        { -0.6f, 0.2f, -0.8f },     // Requi
        { 0.3f, 0.8f, -0.2f },     // Dona
        { -0.4f, -0.1f, -0.8f },     // Ave
        { -0.1f, 0.7f, -0.2f },     // Amen
        { -0.3f, -0.3f, -0.3f },     // Rex
        { 0.5f, 0.5f, 0.5f },     // Lux
        { 0.5f, 0.5f, 0.5f },     // Pax
        { 0.7f, 0.7f, 0.7f },     // Nox
        { 0.0f, 0.0f, 0.0f },     // Vox
        { 0.6f, 0.6f, 0.6f },     // Crux
        { 0.1f, 0.1f, 0.1f },     // Sol
        { 0.7f, 0.7f, 0.7f },     // Mors
        { -0.1f, -0.1f, -0.1f },     // Cor
        { -0.5f, -0.5f, -0.5f },     // Sanc
        { -0.1f, -0.1f, -0.1f },     // Glo
        { 0.9f, 0.9f, 0.9f },     // Dom
    };
};

} // namespace jousimies::dsp
