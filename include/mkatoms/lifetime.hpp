#ifndef MKATOMS_LIFETIME_HPP
#define MKATOMS_LIFETIME_HPP

// Marks a function's result as referring to the object or the parameter that the mark follows.
#if __has_cpp_attribute(clang::lifetimebound)
#define MKATOMS_LIFETIME_BOUND [[clang::lifetimebound]]
#else
#define MKATOMS_LIFETIME_BOUND
#endif

#endif // MKATOMS_LIFETIME_HPP
