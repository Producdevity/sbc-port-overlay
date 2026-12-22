// SPDX-License-Identifier: MIT
#ifndef SPO_HPP
#define SPO_HPP
#include "spo.h"
#include <atomic>
#include <cstddef>
#include <utility>
namespace spo {
class session {
    spo_result result_;
    bool owns_;

  public:
    explicit session(const spo_config &config) noexcept
        : result_(spo_init(&config)), owns_(result_ == SPO_OK) {}
    ~session() {
        if (owns_)
            spo_shutdown();
    }
    session(const session &) = delete;
    session &operator=(const session &) = delete;
    session(session &&other) noexcept : result_(other.result_), owns_(other.owns_) {
        other.owns_ = false;
    }
    session &operator=(session &&) = delete;
    spo_result result() const noexcept {
        return result_;
    }
};
// A menu tab whose options store straight into the port's atomics. Each starts at the value its
// atomic holds, or at the saved one. The atomics must outlive the overlay.
class page {
    spo_id id_ = 0;
    spo_result result_;

    static spo_option_desc describe(spo_option_type type, const char *key, const char *label,
                                    const char *help) noexcept {
        spo_option_desc option{};
        option.struct_size = sizeof(option);
        option.type = type;
        option.key = key;
        option.label = label;
        option.help = help;
        return option;
    }
    template <typename T> static spo_result store(spo_id, int32_t value, void *target) {
        static_cast<std::atomic<T> *>(target)->store(static_cast<T>(value));
        return SPO_OK;
    }
    template <typename T> page &add(spo_option_desc option, std::atomic<T> &value) noexcept {
        option.default_value = static_cast<int32_t>(value.load());
        option.on_change = store<T>;
        option.user = &value;
        return add(option);
    }
    page &add(spo_option_desc option) noexcept {
        spo_id id = 0;
        option.page = id_;
        const spo_result result = id_ ? spo_register_option(&option, &id) : result_;
        if (result_ == SPO_OK)
            result_ = result;
        return *this;
    }

  public:
    page(const char *key, const char *label) noexcept {
        spo_page_desc description{};
        description.struct_size = sizeof(description);
        description.key = key;
        description.label = label;
        result_ = spo_register_page(&description, &id_);
    }
    page &toggle(const char *key, const char *label, const char *help,
                 std::atomic<bool> &value) noexcept {
        return add(describe(SPO_TOGGLE, key, label, help), value);
    }
    template <std::size_t N>
    page &choice(const char *key, const char *label, const char *help,
                 const char *const (&choices)[N], std::atomic<int> &value) noexcept {
        spo_option_desc option = describe(SPO_CHOICE, key, label, help);
        option.choices = choices;
        option.choice_count = N;
        return add(option, value);
    }
    page &integer(const char *key, const char *label, const char *help, int32_t minimum,
                  int32_t maximum, int32_t step, std::atomic<int> &value) noexcept {
        spo_option_desc option = describe(SPO_INTEGER, key, label, help);
        option.minimum = minimum;
        option.maximum = maximum;
        option.step = step;
        return add(option, value);
    }
    page &action(const char *key, const char *label, const char *help, spo_action_fn run,
                 void *user = nullptr) noexcept {
        spo_option_desc option = describe(SPO_ACTION, key, label, help);
        option.on_action = run;
        option.user = user;
        return add(option);
    }
    // SPO_OK, or the first error of the page and its options.
    spo_result result() const noexcept {
        return result_;
    }
};
} // namespace spo
#endif
