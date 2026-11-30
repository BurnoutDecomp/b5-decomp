// Shared by the ARTIST stdc entry at 0x82BC72F0 and the inlined filesys use at 0x82BBEC5C.
    s8 lcA;
    s8 lcB;
    do
    {
        lcA = static_cast<s8>(*lpcA++);
        lcB = static_cast<s8>(*lpcB++);

        if (lcA >= 'A' && lcA <= 'Z' && lcB >= 'a' && lcB <= 'z')
        {
            lcA = static_cast<s8>(lcA + 32);
        }
        else if (lcA >= 'a' && lcA <= 'z' && lcB >= 'A' && lcB <= 'Z')
        {
            lcA = static_cast<s8>(lcA - 32);
        }
    }
    while (lcA != 0 && lcB != 0 && lcA == lcB);

    if (lcA > lcB)
    {
        return 1;
    }
    if (lcA < lcB)
    {
        return -1;
    }
    return 0;
