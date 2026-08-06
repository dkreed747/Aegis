#include "aegis/api/ChannelHistorySerializer.hpp"

#include "aegis/api/SnapshotSerializer.hpp"
#include "aegis/core/JsonWriter.hpp"

static const uint8_t kValuePrecision = 4U;

struct Bucket {
  int64_t tMs = 0;
  aegis::core::flt32_t minValue = 0.0F;
  aegis::core::flt32_t maxValue = 0.0F;
  bool filled = false;
};

static std::vector<Bucket> minMaxBuckets(const std::vector<aegis::state::ChannelSeries::Sample>& samples,
                                         int64_t fromMs, int64_t toMs, uint32_t points) {
  std::vector<Bucket> buckets;
  if (samples.empty() || (points == 0U) || (toMs <= fromMs)) {
    return buckets;
  }
  const int64_t span = toMs - fromMs;
  const int64_t width = (span + static_cast<int64_t>(points) - 1) / static_cast<int64_t>(points);
  if (width <= 0) {
    return buckets;
  }
  buckets.resize(points);
  for (const aegis::state::ChannelSeries::Sample& sample : samples) {
    int64_t index = (sample.tMs - fromMs) / width;
    if (index < 0) {
      index = 0;
    }
    if (index >= static_cast<int64_t>(points)) {
      index = static_cast<int64_t>(points) - 1;
    }
    Bucket& bucket = buckets[static_cast<std::size_t>(index)];
    if (!bucket.filled) {
      bucket.tMs = fromMs + (index * width) + (width / 2);
      bucket.minValue = sample.value;
      bucket.maxValue = sample.value;
      bucket.filled = true;
    } else {
      if (sample.value < bucket.minValue) {
        bucket.minValue = sample.value;
      }
      if (sample.value > bucket.maxValue) {
        bucket.maxValue = sample.value;
      }
    }
  }
  return buckets;
}

namespace aegis::api {

std::string serializeChannelHistory(const std::string& vehicleText, int64_t fromMs, int64_t toMs, uint32_t points,
                                    bool minMax, const std::vector<ChannelWindow>& windows) {
  std::string out;
  core::JsonWriter writer(&out);
  writer.beginObject();
  writer.key("v");
  writer.writeInt(kApiVersion);
  writer.key("vehicle");
  writer.writeString(vehicleText);
  writer.key("fromMs");
  writer.writeInt(fromMs);
  writer.key("toMs");
  writer.writeInt(toMs);
  writer.key("agg");
  writer.writeString(minMax ? "minmax" : "raw");
  writer.key("channels");
  writer.beginArray();
  for (const ChannelWindow& window : windows) {
    writer.beginObject();
    writer.key("id");
    writer.writeString(window.id);
    writer.key("seq");
    writer.writeUInt(window.sequence);
    if (minMax) {
      const std::vector<Bucket> buckets = minMaxBuckets(window.samples, fromMs, toMs, points);
      writer.key("t");
      writer.beginArray();
      for (const Bucket& bucket : buckets) {
        if (bucket.filled) {
          writer.writeInt(bucket.tMs);
        }
      }
      writer.endArray();
      writer.key("min");
      writer.beginArray();
      for (const Bucket& bucket : buckets) {
        if (bucket.filled) {
          writer.writeNumber(static_cast<core::flt64_t>(bucket.minValue), kValuePrecision);
        }
      }
      writer.endArray();
      writer.key("max");
      writer.beginArray();
      for (const Bucket& bucket : buckets) {
        if (bucket.filled) {
          writer.writeNumber(static_cast<core::flt64_t>(bucket.maxValue), kValuePrecision);
        }
      }
      writer.endArray();
    } else {
      writer.key("t");
      writer.beginArray();
      for (const state::ChannelSeries::Sample& sample : window.samples) {
        writer.writeInt(sample.tMs);
      }
      writer.endArray();
      writer.key("val");
      writer.beginArray();
      for (const state::ChannelSeries::Sample& sample : window.samples) {
        writer.writeNumber(static_cast<core::flt64_t>(sample.value), kValuePrecision);
      }
      writer.endArray();
    }
    writer.endObject();
  }
  writer.endArray();
  writer.endObject();
  return out;
}

}  // namespace aegis::api
