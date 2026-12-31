// Keep emulator headers separate from the AVR host shims.
#include <absim.hpp>
#include <bitsery/bitsery.h>
#include <bitsery/brief_syntax/array.h>
#include <bitsery/brief_syntax/map.h>
#include <bitsery/brief_syntax/vector.h>
#include <bitsery/ext/std_bitset.h>
#include <bitsery/ext/std_map.h>
#include <bitsery/adapter/stream.h>
#include <bitsery/traits/vector.h>
#include <sstream>
#include <stdexcept>
#include "../save-core/Host.hpp"

// Ardens defines this adapter locally in absim_snapshot.cpp.
namespace bitsery {
template <class S, size_t N> void serialize(S &s, std::bitset<N> &b) {
    s.ext(b, ext::StdBitset{});
}
}   // namespace bitsery
using namespace std;
static absim::savedata_t decode(const string &bytes) {
    istringstream input(bytes);
    bitsery::Deserializer<bitsery::InputStreamAdapter> reader(input);
    absim::savedata_t data{};
    reader(data);
    if (reader.adapter().error() != bitsery::ReaderError::NoError || !reader.adapter().isCompletedSuccessfully())
        throw runtime_error("Invalid Ardens container");
    return data;
}
static constexpr size_t first = FX_SAVE_PAGE * 256u / 4096;
static_assert(first * 4096 + FX_SAVE_BYTES == absim::w25q128_t::DATA_BYTES);
SaveImage unpack(const string &bytes) {
    auto data = decode(bytes);
    SaveImage raw;
    raw.fill(255);
    bool found = false;
    for (auto &[i, sector] : data.fx_sectors) {
        if (i < first || i >= first + raw.size() / 4096)
            continue;
        copy(sector.begin(), sector.end(), raw.begin() + (i - first) * 4096);
        found = true;
    }
    if (!found)
        throw runtime_error("No FX save sectors in this Ardens file");
    return raw;
}
string repack(const string &bytes, const SaveImage &raw) {
    absim::savedata_t data{};
    if (!bytes.empty())
        data = decode(bytes);
    for (size_t i = 0; i < raw.size() / 4096; i++)
        copy_n(raw.begin() + 4096 * i, 4096, data.fx_sectors[first + i].begin());
    ostringstream out;
    bitsery::Serializer<bitsery::OutputStreamAdapter> writer(out);
    writer(data);
    writer.adapter().flush();
    return out.str();
}
