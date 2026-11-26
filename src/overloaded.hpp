#ifndef MKATOMS_OVERLOADED_HPP
#define MKATOMS_OVERLOADED_HPP

namespace mkatoms {

// A visitor made of the overloads of several callables.
// NOLINTNEXTLINE(misc-multiple-inheritance): a visitor inherits the call operator of each callable
template <typename... Callables> struct Overloaded : Callables... {
    using Callables::operator()...;
};

// Makes a visitor of the callables it is given.
template <typename... Callables> Overloaded(Callables...) -> Overloaded<Callables...>;

} // namespace mkatoms

#endif // MKATOMS_OVERLOADED_HPP
