#pragma once

/**
 * Stable persisted keys. Never reuse or renumber a published value.
 * 1xx numeric currencies, 2xx numeric consumables, 3xx vanity.
 */
struct BeachResourceKey
{
    inline static constexpr int32 Gold = 1;
    inline static constexpr int32 Iron = 2;
    inline static constexpr int32 NoodleToken = 3;

    inline static constexpr int32 SupplyRiceWine = 101;
    inline static constexpr int32 SupplySpicyNoodles = 102;
    inline static constexpr int32 SupplyFirestorm = 103;
    inline static constexpr int32 SupplyBirds = 104;

    inline static constexpr int32 Vanity201 = 201;

    static bool IsVanity(int32 Key) { return Key >= 200 && Key < 300; }
    static bool IsKnownVanity(int32 Key) { return Key == Vanity201; }
    static bool IsKnownNumeric(int32 Key)
    {
        return Key == Gold || Key == Iron || Key == NoodleToken
            || Key == SupplyRiceWine || Key == SupplySpicyNoodles
            || Key == SupplyFirestorm || Key == SupplyBirds;
    }
    static bool IsSupply(int32 Key)
    {
        return Key >= SupplyRiceWine && Key <= SupplyBirds;
    }
};
