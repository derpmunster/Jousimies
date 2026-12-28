// Written by tools/art/pack.py from the drawing the owner approved: never by hand.
#pragma once
namespace jousimies
{
/** For each of the three curtains: the phases of its slow wave, of its quick one and of its height. */
inline constexpr float kSkyFolds[3][3][10] = {
    { { 2.074f, 2.545f, 3.609f, 3.180f, 3.543f, 3.578f }, { 1.009f, 0.002f, 1.360f, 2.311f, 0.013f, 1.213f, 6.223f, 4.942f, 0.762f, 1.418f }, { 3.087f, 1.472f, 0.425f, 4.477f, 5.106f, 3.444f, 3.983f, 1.063f, 3.481f } },
    { { 4.860f, 2.756f, 5.392f, 4.379f, 0.591f, 6.127f }, { 4.096f, 0.275f, 0.126f, 5.270f, 3.687f, 1.411f, 4.721f, 1.656f, 2.637f, 2.832f }, { 0.770f, 1.621f, 2.548f, 6.086f, 1.019f, 5.384f, 1.024f, 2.122f, 4.256f } },
    { { 2.053f, 6.200f, 2.002f, 4.952f, 5.463f, 2.456f }, { 5.465f, 1.801f, 3.788f, 4.883f, 4.497f, 5.749f, 5.403f, 5.767f, 0.167f, 2.746f }, { 6.004f, 1.304f, 5.203f, 0.937f, 3.220f, 0.854f, 4.327f, 5.286f, 2.672f } } };
}
