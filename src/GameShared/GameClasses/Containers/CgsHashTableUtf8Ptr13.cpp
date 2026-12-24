#include "GameShared/GameClasses/Containers/CgsHashTable.h"
#include "GameShared/GameClasses/Fonts/CgsUnicode.h"

namespace CgsContainers
{
    template class HashTable<u32, const CgsUnicode::CgsUtf8*, 13>;
}
