#pragma once

#include "mbox/i18n/Translation.h"

/** One function per file of translations. */
namespace mbox::i18n::catalogues
{
std::span<const Entry> french() noexcept;
std::span<const Entry> english() noexcept;
std::span<const Entry> german() noexcept;
std::span<const Entry> spanish() noexcept;
std::span<const Entry> italian() noexcept;
std::span<const Entry> portuguese() noexcept;
std::span<const Entry> polish() noexcept;
} // namespace mbox::i18n::catalogues
