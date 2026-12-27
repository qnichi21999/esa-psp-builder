#pragma once
#include <cstdint>
#include <limits>
#include <string>

namespace esa {
// The PSP's FPU has no double-precision instructions. Fusion stores numbers
// as binary64, including some integer IDs that would lose precision in float.
// An integer literal has an exact representation and a unique encoding,
// except for signed zero. NaNs cannot equal any such constant.
template<int K>
inline __attribute__((always_inline)) bool number_is(double value){
    static_assert(sizeof(double)==8 && std::numeric_limits<double>::is_iec559,
                  "requires IEEE binary64");
    constexpr double target=K;
    std::uint64_t a,b;
    __builtin_memcpy(&a,&value,sizeof a);
    __builtin_memcpy(&b,&target,sizeof b);
    return K==0?(a<<1)==0:a==b;
}

// Exactly equivalent to byte_at(str, i) == key. Stop at embedded NULs like
// the original C extension, and avoid constructing a temporary std::string.
inline bool byte_is(const std::string &str,int i,const std::string &key){
    if(i<0 || static_cast<std::size_t>(i)>=str.size())return key.empty();
    if(key.empty())return __builtin_memchr(str.data(),0,i+1)!=nullptr;
    if(key.size()!=1 || str[i]!=key[0] || !str[i])return false;
    return !i || !__builtin_memchr(str.data(),0,i);
}
}
