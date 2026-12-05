#ifndef BH_STRING
#define BH_STRING

#include <array>
#include <cstdint>
#include <meta>
#include <numeric>
#include <ranges>
#include <string>
#include <type_traits>
#include <vector>

#include "Utils.hpp"
#include "driver/gpio.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_err.h"
#include "hal/adc_types.h"

namespace bh {

static constexpr std::uint8_t threshold{100};

struct ADC {
  static ADC &instance() noexcept {
    static ADC instance;
    return instance;
  }

  ADC(const ADC &) = delete;
  ADC &operator=(const ADC &) = delete;
  ADC(ADC &&) = delete;
  ADC &operator=(ADC &&) = delete;

  ::adc_oneshot_unit_handle_t handle() const noexcept { return m_adc; }

private:
  ADC() noexcept {
    ::adc_oneshot_unit_init_cfg_t cfg{};
    cfg.unit_id = ::ADC_UNIT_1;
    ESP_ERROR_CHECK(::adc_oneshot_new_unit(&cfg, &m_adc));
  }

  ~ADC() noexcept { ESP_ERROR_CHECK(::adc_oneshot_del_unit(m_adc)); }

  ::adc_oneshot_unit_handle_t m_adc{};
};

template <std::uint8_t Num>
concept StringIndex = Num < 4;

template <::gpio_num_t PIN, std::uint8_t N, std::uint8_t Count>
  requires StringIndex<N>
class String final {
public:
  explicit String(const bh::FretValues &fretValues) noexcept;
  inline ~String() noexcept = default;

  inline void read() noexcept {
    int adcRead;
    if (::adc_oneshot_read(m_adc, ::ADC_CHANNEL_0, &adcRead) != ESP_OK) {
      return;
    }

    contract_assert(m_it < Count);
    m_reads[m_it++] = std::saturating_cast<std::uint16_t>(adcRead);
    if (m_it >= Count) {
      m_it = 0;
      m_average = std::accumulate(m_reads, m_reads + Count, 0) / Count;
    }
  }

  inline void check(std::uint32_t &note) const noexcept {

    constexpr std::uint8_t shift = 2 + N * 5;

    for (auto [i, fretVal] : std::ranges::views::enumerate(m_fretValues) |
                                 std::ranges::views::as_const) {
      if (fretVal - threshold <= m_average &&
          m_average <= fretVal + threshold) {
        note |= static_cast<std::uint32_t>(i) << shift;
        return;
      }
    }
  }

private:
  const std::array<std::uint16_t, 24> &m_fretValues;
  ::adc_oneshot_unit_handle_t m_adc{ADC::instance().handle()};

  std::uint16_t m_reads[Count];
  std::uint16_t m_average{};
  std::uint8_t m_it{};
};

template <::gpio_num_t PIN, std::uint8_t N, std::uint8_t Count>
  requires StringIndex<N>
String<PIN, N, Count>::String(
    const std::array<std::uint16_t, 24> &fretValues) noexcept
    : m_fretValues(fretValues) {

  ::gpio_config_t cfg;

  cfg.pin_bit_mask = 1ULL << PIN;
  cfg.mode = ::GPIO_MODE_INPUT;
  cfg.pull_up_en = ::GPIO_PULLUP_DISABLE;
  cfg.pull_down_en = ::GPIO_PULLDOWN_ENABLE;
  cfg.intr_type = ::GPIO_INTR_POSEDGE;

  ::gpio_config(&cfg);
}

template <std::uint8_t Count> inline consteval auto StringsClass() {
  class Strings;

  consteval {
    static constexpr auto GPIOS =
        std::array{::GPIO_NUM_1, ::GPIO_NUM_2, ::GPIO_NUM_3, ::GPIO_NUM_4};
    std::vector<std::meta::info> members;

    template for (constexpr auto i :
                  std::define_static_array(std::ranges::views::iota(
                      0, static_cast<int>(GPIOS.size())))) {
      constexpr gpio_num_t gpio = GPIOS[i];
      std::string name = "string";
      name.push_back(static_cast<char>('1' + i));
      members.push_back(std::meta::data_member_spec(^^String<gpio, i, Count>,
                                                    {
                                                        .name = name}));
    }
    std::meta::define_aggregate(^^Strings, members);
  }

  class StringMethod : protected Strings {
  private:
    static Strings makeStrings(const bh::FretValues &fretValues) {
      return [](const auto &initial_value) {
        constexpr auto [... members] =
        [:std::meta::reflect_constant_array(
              std::meta::nonstatic_data_members_of(
                  ^^Strings, std::meta::access_context::current())):];

        return Strings{
            typename[:std::meta::type_of(members):]{initial_value}...};
      }(fretValues);
    }

  public:
    explicit StringMethod(const bh::FretValues &fretValues) noexcept
        : Strings(makeStrings(fretValues)) {}

    inline void read() noexcept {
      for (std::uint8_t i{}; i < Count; ++i) {
        template for (constexpr auto member : std::define_static_array(
                          std::meta::nonstatic_data_members_of(
                              ^^Strings,
                              std::meta::access_context::current()))) {
          this->[:member:].read();
        }
      }
    }

    inline void play(std::uint32_t &val) noexcept {
      template for (constexpr auto member : std::define_static_array(
                        std::meta::nonstatic_data_members_of(
                            ^^Strings, std::meta::access_context::current()))) {
        this->[:member:].check(val);
      }
    }
  };

  // Expose the generated type without constructing hardware or needing frets.
  return std::type_identity<StringMethod>{};
}

template <std::uint8_t Count = 1>
  requires(Count > 0)
using StringMembers = decltype(StringsClass<Count>())::type;

} // namespace bh

#endif
