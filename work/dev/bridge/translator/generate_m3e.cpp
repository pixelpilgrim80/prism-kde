// SPDX-License-Identifier: GPL-3.0-or-later
// PRISM Monet Translator 5.3.10 driver:
//   libprism_m3e (Material 3 Expressive / CMF 2026 + single-seed triadic functional palettes C++20)
//   -> KDE 5.3.10 semantic role translator (monet::kde::map, full Selection palette)
//   -> libprism_rmcc (RMCC v2 conservative WCAG guarantor on TonalPalette T0..T100).
#include <monet/kde_colors.h>
#include "extraction.hpp"
#include "prism_rmcc/rmcc.hpp"

#include <QCoreApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QString>

#include <array>
#include <charconv>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <locale>
#include <map>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#ifndef PRISM_MONET_RELEASE
#define PRISM_MONET_RELEASE "5.4.1"
#endif

namespace monet::kde {
namespace {
constexpr std::array<std::string_view, 20> kNeededRoles{
    "error", "inverse_primary", "inverse_surface",
    "on_primary", "on_primary_container", "on_surface", "on_surface_variant",
    "positive", "primary", "primary_container", "primary_dim", "secondary",
    "surface", "surface_container", "surface_container_high", "surface_container_highest",
    "surface_container_low", "surface_container_lowest", "tertiary", "warning",
};
}  // namespace

std::span<const std::string_view> required_roles() noexcept { return kNeededRoles; }
}  // namespace monet::kde

namespace {

namespace fs = std::filesystem;
namespace m3e = prism::m3e;
namespace rmcc = prism::rmcc;

std::uint32_t parse_seed_arg(std::string_view text) {
  if (text.starts_with("#")) text.remove_prefix(1);
  if (text.starts_with("0x") || text.starts_with("0X")) text.remove_prefix(2);
  std::uint32_t v = 0;
  const auto r = std::from_chars(text.data(), text.data() + text.size(), v, 16);
  if (r.ec != std::errc{} || r.ptr != text.data() + text.size() ||
      (text.size() != 6 && text.size() != 8))
    throw std::invalid_argument("seed must be RRGGBB or AARRGGBB");
  return text.size() == 6 ? (v | 0xff000000u) : v;
}

double parse_double_arg(const std::string& value, const char* name) {
  std::size_t n = 0;
  const double v = std::stod(value, &n);
  if (n != value.size() || !std::isfinite(v))
    throw std::invalid_argument(std::string("invalid ") + name);
  return v;
}

monet::engine::Variant to_legacy_variant(m3e::Variant v) noexcept {
  switch (v) {
    case m3e::Variant::Neutral: return monet::engine::Variant::neutral;
    case m3e::Variant::TonalSpot: return monet::engine::Variant::tonal_spot;
    case m3e::Variant::Expressive: return monet::engine::Variant::expressive;
    case m3e::Variant::Vibrant: return monet::engine::Variant::vibrant;
    case m3e::Variant::Cmf: return monet::engine::Variant::cmf;
  }
  return monet::engine::Variant::expressive;
}

monet::engine::Spec to_legacy_spec(m3e::SpecVersion s) noexcept {
  return s == m3e::SpecVersion::Spec2026 ? monet::engine::Spec::v2026 : monet::engine::Spec::v2025;
}

std::map<std::string, std::uint32_t> project_roles(const m3e::RoleSet& rs,
                                                   const m3e::FunctionalRoleSet& fs) {
  std::map<std::string, std::uint32_t> values;
  for (std::string_view name : monet::kde::required_roles()) {
    const std::string key(name);
    if (const auto fit = fs.by_name.find(key); fit != fs.by_name.end()) {
      values.emplace(key, fit->second);
      continue;
    }
    const auto it = rs.by_name.find(key);
    if (it == rs.by_name.end())
      throw monet::engine::Unsupported("m3e role set missing required role: " + key);
    values.emplace(key, it->second);
  }
  return values;
}

void apply_rmcc_to_document(monet::kde::Document& doc, const rmcc::KdeSchemeReport& rep) {
  std::map<std::pair<std::string, std::string>, std::uint32_t> refined;
  for (const auto& s : rep.slots) {
    if (s.changed) refined.emplace(std::pair{s.group, s.key}, s.final_argb);
  }
  for (auto& entry : doc.colors) {
    if (const auto it = refined.find({entry.group, entry.key}); it != refined.end()) {
      entry.argb = it->second;
    }
  }
}

struct ProduceRequest {
  std::uint32_t seed1_argb = 0xff4285f4u;
  std::optional<std::uint32_t> seed2_argb;
  m3e::Variant variant = m3e::Variant::Expressive;
  m3e::SpecVersion spec = m3e::SpecVersion::Spec2025;
  bool spec_explicit = false;
  double contrast = 0.0;
  bool rmcc_enabled = true;
  rmcc::Settings rmcc_cfg;
};

struct ProduceOutput {
  monet::kde::Document light;
  monet::kde::Document dark;
  rmcc::KdeSchemeReport rmcc_light;
  rmcc::KdeSchemeReport rmcc_dark;
  std::string light_colors;
  std::string dark_colors;
  std::string metadata_json;
  int req_spec_num = 2025;
  int eff_spec_num = 2025;
  const char* rmcc_tag = "v2-conservative-aa";
};

ProduceOutput run_translation(const ProduceRequest& req) {
  const m3e::SpecVersion spec =
      req.spec_explicit
          ? req.spec
          : ((req.variant == m3e::Variant::Cmf) ? m3e::SpecVersion::Spec2026
                                                : m3e::SpecVersion::Spec2025);

  const m3e::Hct h1 = m3e::hct_from_argb(req.seed1_argb);
  const auto h2 =
      req.seed2_argb ? std::optional<m3e::Hct>{m3e::hct_from_argb(*req.seed2_argb)} : std::nullopt;

  // Always produce both isDark=false (Light) and isDark=true (Dark) for KDE catalog.
  const m3e::RoleSet light_rs =
      m3e::resolve_roles(req.variant, h1, h2, false, m3e::Platform::Phone, spec, req.contrast);
  const m3e::RoleSet dark_rs =
      m3e::resolve_roles(req.variant, h1, h2, true, m3e::Platform::Phone, spec, req.contrast);
  const m3e::FunctionalRoleSet light_func = m3e::resolve_functional_roles(
      req.variant, h1, h2, false, m3e::Platform::Phone, spec, req.contrast);
  const m3e::FunctionalRoleSet dark_func = m3e::resolve_functional_roles(
      req.variant, h1, h2, true, m3e::Platform::Phone, spec, req.contrast);

  auto light_roles = project_roles(light_rs, light_func);
  auto dark_roles = project_roles(dark_rs, dark_func);

  const monet::engine::Spec legacy_eff_spec = to_legacy_spec(light_rs.spec_effective);
  monet::engine::Config cfg{req.seed1_argb, to_legacy_variant(req.variant), false, req.contrast,
                            to_legacy_spec(spec), monet::engine::Catalog::ruby};
  auto light = monet::kde::map(
      monet::kde::RoleValues{cfg, legacy_eff_spec, light_roles, dark_roles});
  cfg.dark = true;
  auto dark = monet::kde::map(
      monet::kde::RoleValues{cfg, legacy_eff_spec, std::move(dark_roles), std::move(light_roles)});

  rmcc::KdeSchemeReport rmcc_light;
  rmcc::KdeSchemeReport rmcc_dark;
  if (req.rmcc_enabled) {
    rmcc_light = rmcc::refine_kde_scheme(light_rs, dark_rs, light_func, dark_func, req.rmcc_cfg);
    rmcc_dark = rmcc::refine_kde_scheme(dark_rs, light_rs, dark_func, light_func, req.rmcc_cfg);
    if (req.rmcc_cfg.scope == rmcc::Scope::Apply) {
      apply_rmcc_to_document(light, rmcc_light);
      apply_rmcc_to_document(dark, rmcc_dark);
    }
  }

  const int req_spec_num = (spec == m3e::SpecVersion::Spec2026) ? 2026 : 2025;
  const int eff_spec_num = (light_rs.spec_effective == m3e::SpecVersion::Spec2026) ? 2026 : 2025;
  const char* rmcc_tag = "v2-custom";
  if (!req.rmcc_enabled) {
    rmcc_tag = "off";
  } else if (req.rmcc_cfg.scope == rmcc::Scope::Audit) {
    rmcc_tag = "v2-audit";
  } else if (req.rmcc_cfg.preserve_conforming && req.rmcc_cfg.text_threshold == 4.5 &&
             req.rmcc_cfg.decoration_threshold == 3.0 && req.rmcc_cfg.surface_threshold == 0.0) {
    rmcc_tag = "v2-conservative-aa";
  } else if (req.rmcc_cfg.preserve_conforming && req.rmcc_cfg.text_threshold == 7.0 &&
             req.rmcc_cfg.decoration_threshold == 3.0 && req.rmcc_cfg.surface_threshold == 0.0) {
    rmcc_tag = "v2-conservative-aaa";
  }
  std::ostringstream metadata;
  metadata.imbue(std::locale::classic());
  metadata << "{\n"
           << "  \"adapter\": \"monet-kde-color-adapter-r1\",\n"
           << "  \"grammar\": \"5.3.10\",\n"
           << "  \"engine\": \"prism-m3e-cpp20\",\n"
           << "  \"seed_argb\": " << req.seed1_argb << ",\n";
  if (req.seed2_argb) metadata << "  \"seed2_argb\": " << *req.seed2_argb << ",\n";
  metadata << "  \"variant_ordinal\": " << static_cast<int>(cfg.variant) << ",\n"
           << "  \"variant\": \"" << m3e::variant_name(req.variant) << "\",\n"
           << "  \"contrast\": " << std::setprecision(17) << req.contrast << ",\n"
           << "  \"requested_spec\": " << req_spec_num << ",\n"
           << "  \"effective_spec\": " << eff_spec_num << ",\n"
           << "  \"catalog\": \"m3e\",\n"
           << "  \"rmcc\": \"" << rmcc_tag << "\",\n"
           << "  \"rmcc_stats\": {\n"
           << "    \"text_threshold\": " << req.rmcc_cfg.text_threshold << ",\n"
           << "    \"decoration_threshold\": " << req.rmcc_cfg.decoration_threshold << ",\n"
           << "    \"surface_threshold\": " << req.rmcc_cfg.surface_threshold << ",\n"
           << "    \"light_refined\": " << rmcc_light.summary.pass_refined << ",\n"
           << "    \"dark_refined\": " << rmcc_dark.summary.pass_refined << ",\n"
           << "    \"light_unsat\": " << rmcc_light.summary.unsat << ",\n"
           << "    \"dark_unsat\": " << rmcc_dark.summary.unsat << "\n"
           << "  },\n"
           << "  \"disabled\": \"DERIVED: KDE mix(foreground, normal background, 0.55); Disabled Selection uses Window\",\n"
           << "  \"inactive\": \"POLICY: explicit Inactive subgroups; KDE effects/tint disabled\"\n"
           << "}\n";

  std::string light_colors = monet::kde::serialize(light);
  std::string dark_colors = monet::kde::serialize(dark);
  return ProduceOutput{
      std::move(light), std::move(dark), std::move(rmcc_light), std::move(rmcc_dark),
      std::move(light_colors), std::move(dark_colors), metadata.str(),
      req_spec_num, eff_spec_num, rmcc_tag};
}

QJsonObject produce_image_json(const QString& image_path, int select_position, ProduceRequest req) {
  if (select_position < 1) throw std::invalid_argument("select position must be >= 1");
  const auto extracted = prism::seed::extract(image_path, /*with_preview=*/false);
  const auto seed_doc = prism::seed::result_json(extracted, select_position - 1);
  const auto selected = seed_doc.value(QStringLiteral("selected_seed")).toObject();
  const auto argb_str = selected.value(QStringLiteral("argb")).toString();
  req.seed1_argb = parse_seed_arg(argb_str.toStdString());
  if (req.variant == m3e::Variant::Cmf && seed_doc.contains(QStringLiteral("secondary_seed"))) {
    const auto sec = seed_doc.value(QStringLiteral("secondary_seed")).toObject();
    req.seed2_argb = parse_seed_arg(sec.value(QStringLiteral("argb")).toString().toStdString());
  }

  const auto produced = run_translation(req);
  const auto meta_doc = QJsonDocument::fromJson(QByteArray::fromStdString(produced.metadata_json));
  if (!meta_doc.isObject()) throw std::runtime_error("internal metadata serialization error");

  QJsonObject seed_out{
      {QStringLiteral("sha256"), seed_doc.value(QStringLiteral("sha256"))},
      {QStringLiteral("argb"), argb_str},
      {QStringLiteral("policy"), seed_doc.value(QStringLiteral("policy"))},
      {QStringLiteral("used_fallback"), seed_doc.value(QStringLiteral("used_fallback"))},
  };
  QJsonObject schemes_out{
      {QStringLiteral("Light"), QString::fromStdString(produced.light_colors)},
      {QStringLiteral("Dark"), QString::fromStdString(produced.dark_colors)},
  };
  return QJsonObject{
      {QStringLiteral("ok"), true},
      {QStringLiteral("seed"), seed_out},
      {QStringLiteral("translator"), meta_doc.object()},
      {QStringLiteral("schemes"), schemes_out},
  };
}

int run_batch_jsonl(int argc, char** argv) {
  QCoreApplication app(argc, argv);
  std::string line;
  while (std::getline(std::cin, line)) {
    if (line.empty()) continue;
    try {
      const auto doc = QJsonDocument::fromJson(QByteArray::fromStdString(line));
      if (!doc.isObject()) throw std::invalid_argument("expected JSON object request");
      const auto obj = doc.object();
      const auto image = obj.value(QStringLiteral("image")).toString();
      if (image.isEmpty()) throw std::invalid_argument("missing image field");
      const int select_pos = obj.value(QStringLiteral("select")).toInt(1);

      ProduceRequest req;
      if (obj.contains(QStringLiteral("variant")))
        req.variant = m3e::parse_variant(obj.value(QStringLiteral("variant")).toString().toStdString());
      if (obj.contains(QStringLiteral("spec"))) {
        req.spec_explicit = true;
        const int s = obj.value(QStringLiteral("spec")).toInt(2025);
        if (s == 2025) req.spec = m3e::SpecVersion::Spec2025;
        else if (s == 2026) req.spec = m3e::SpecVersion::Spec2026;
        else throw std::invalid_argument("requested spec must be 2025 or 2026");
      }
      if (obj.contains(QStringLiteral("contrast"))) {
        req.contrast = obj.value(QStringLiteral("contrast")).toDouble(0.0);
        if (!std::isfinite(req.contrast)) throw std::invalid_argument("invalid contrast");
      }
      const auto out = produce_image_json(image, select_pos, req);
      const auto encoded = QJsonDocument(out).toJson(QJsonDocument::Compact);
      std::cout.write(encoded.constData(), encoded.size());
      std::cout.put('\n');
      std::cout.flush();
    } catch (const std::exception& e) {
      QJsonObject err{
          {QStringLiteral("ok"), false},
          {QStringLiteral("error"), QString::fromUtf8(e.what())},
      };
      const auto encoded = QJsonDocument(err).toJson(QJsonDocument::Compact);
      std::cout.write(encoded.constData(), encoded.size());
      std::cout.put('\n');
      std::cout.flush();
    }
  }
  return 0;
}

}  // namespace

int main(int argc, char** argv) try {
  if (argc == 2) {
    const std::string_view option = argv[1];
    if (option == "--version") {
      std::cout << "PRISM Monet Translator " PRISM_MONET_RELEASE " (m3e+rmcc)\n";
      return 0;
    }
    if (option == "--batch-jsonl") {
      return run_batch_jsonl(argc, argv);
    }
    if (option == "--help" || option == "-h") {
      std::cout
          << "PRISM Monet Translator " PRISM_MONET_RELEASE " (Material 3 Expressive + RMCC v2 C++20)\n"
          << "Uso: prism-monet-translator --output DIR [opzioni]\n"
          << "     prism-monet-translator --image FILE --json-stdout [opzioni]\n"
          << "     prism-monet-translator --batch-jsonl\n"
          << "  --image FILE                Estrae il seed in-process e genera Light/Dark\n"
          << "  --select NUMERO             Posizione seed candidata (default: 1)\n"
          << "  --json-stdout               Stampa JSON compatto (seed+translator+schemes) su stdout\n"
          << "  --batch-jsonl               Modalita worker persistente JSONL su stdin/stdout\n"
          << "  --seed RRGGBB|AARRGGBB      Seed primario S1 (default: FF4285F4)\n"
          << "  --seed2 RRGGBB|AARRGGBB     Seed secondario S2 opzionale (solo per --variant cmf)\n"
          << "  --variant NOME              neutral|tonal_spot|expressive|vibrant|cmf (default: expressive)\n"
          << "  --spec 2025|2026            Specifica richiesta (default: 2025, o 2026 per cmf)\n"
          << "  --contrast NUMERO           Livello di contrasto Material [-1.0..1.0] (default: 0)\n"
          << "  --text-threshold NUM        Soglia WCAG RMCC per testi/WM (default: 4.5)\n"
          << "  --decoration-threshold NUM  Soglia WCAG RMCC per Focus/Hover (default: 3.0)\n"
          << "  --surface-threshold NUM     Soglia RMCC stacco container vs Window (default: 0, spento)\n"
          << "  --rmcc-audit                Esegue RMCC in sola lettura (nessuna modifica colori)\n"
          << "  --rmcc-off                  Disabilita RMCC\n"
          << "  --output DIR                Directory per gli output Light/Dark + TSV\n"
          << "  -h, --help                  Mostra questa guida\n"
          << "  --version                   Mostra la release\n";
      return 0;
    }
  }

  ProduceRequest req;
  fs::path out;
  std::optional<std::string> image_path;
  int select_position = 1;
  bool json_stdout = false;

  for (int i = 1; i < argc; ++i) {
    const std::string_view key = argv[i];
    if (key == "--rmcc-audit") {
      req.rmcc_cfg.scope = rmcc::Scope::Audit;
      continue;
    }
    if (key == "--rmcc-off") {
      req.rmcc_enabled = false;
      continue;
    }
    if (key == "--json-stdout") {
      json_stdout = true;
      continue;
    }
    if (key == "--batch-jsonl") {
      return run_batch_jsonl(argc, argv);
    }
    if (++i >= argc) throw std::invalid_argument("option requires a value");
    const std::string value = argv[i];
    if (key == "--output") {
      out = value;
    } else if (key == "--image") {
      image_path = value;
    } else if (key == "--select") {
      select_position = std::stoi(value);
      if (select_position < 1) throw std::invalid_argument("--select must be >= 1");
    } else if (key == "--seed" || key == "--seed1") {
      req.seed1_argb = parse_seed_arg(value);
    } else if (key == "--seed2") {
      req.seed2_argb = parse_seed_arg(value);
    } else if (key == "--variant") {
      req.variant = m3e::parse_variant(value);
    } else if (key == "--spec") {
      req.spec_explicit = true;
      if (value == "2025") req.spec = m3e::SpecVersion::Spec2025;
      else if (value == "2026") req.spec = m3e::SpecVersion::Spec2026;
      else throw std::invalid_argument("requested spec must be 2025 or 2026");
    } else if (key == "--contrast") {
      req.contrast = parse_double_arg(value, "contrast");
    } else if (key == "--text-threshold") {
      req.rmcc_cfg.text_threshold = parse_double_arg(value, "text-threshold");
    } else if (key == "--decoration-threshold") {
      req.rmcc_cfg.decoration_threshold = parse_double_arg(value, "decoration-threshold");
    } else if (key == "--surface-threshold") {
      req.rmcc_cfg.surface_threshold = parse_double_arg(value, "surface-threshold");
    } else {
      throw std::invalid_argument("unknown option: " + std::string(key));
    }
  }

  if (image_path && json_stdout) {
    QCoreApplication app(argc, argv);
    const auto obj = produce_image_json(QString::fromStdString(*image_path), select_position, req);
    const auto encoded = QJsonDocument(obj).toJson(QJsonDocument::Compact);
    std::cout.write(encoded.constData(), encoded.size());
    std::cout.put('\n');
    return 0;
  }

  if (out.empty()) throw std::invalid_argument("--output directory is required");

  if (image_path) {
    QCoreApplication app(argc, argv);
    const auto extracted =
        prism::seed::extract(QString::fromStdString(*image_path), /*with_preview=*/false);
    const auto seed_doc = prism::seed::result_json(extracted, select_position - 1);
    const auto selected = seed_doc.value(QStringLiteral("selected_seed")).toObject();
    req.seed1_argb = parse_seed_arg(selected.value(QStringLiteral("argb")).toString().toStdString());
    if (req.variant == m3e::Variant::Cmf && seed_doc.contains(QStringLiteral("secondary_seed"))) {
      const auto sec = seed_doc.value(QStringLiteral("secondary_seed")).toObject();
      req.seed2_argb = parse_seed_arg(sec.value(QStringLiteral("argb")).toString().toStdString());
    }
  }

  const auto produced = run_translation(req);

  std::ostringstream audit;
  audit.imbue(std::locale::classic());
  audit << std::setprecision(17);
  audit << "mode\tgroup\tforeground\tbackground\tratio\trequirement\tresult\n";
  for (const auto* doc : {&produced.light, &produced.dark}) {
    for (const auto& a : monet::kde::audit(*doc)) {
      audit << (doc->config.dark ? "Dark" : "Light") << '\t' << a.group << '\t' << a.foreground
            << '\t' << a.background << '\t' << a.ratio << '\t' << a.classification << '\t'
            << (a.minimum == 0 ? "NOT_APPLICABLE" : a.meets ? "CONFORMING" : "INSUFFICIENT")
            << '\n';
    }
  }

  std::vector<std::pair<std::string, std::string>> files{
      {"MonetKDELight.colors", produced.light_colors},
      {"MonetKDEDark.colors", produced.dark_colors},
      {"mapping-light.tsv", monet::kde::mapping_tsv(produced.light)},
      {"mapping-dark.tsv", monet::kde::mapping_tsv(produced.dark)},
      {"contrast.tsv", audit.str()},
      {"metadata.json", produced.metadata_json},
  };
  if (req.rmcc_enabled) {
    files.emplace_back("rmcc-light.tsv", rmcc::to_tsv(produced.rmcc_light));
    files.emplace_back("rmcc-dark.tsv", rmcc::to_tsv(produced.rmcc_dark));
  }

  fs::create_directories(out);
  for (const auto& [name, data] : files) {
    const auto temp = out / (name + ".tmp");
    {
      std::ofstream f(temp, std::ios::binary | std::ios::trunc);
      f.exceptions(std::ios::badbit | std::ios::failbit);
      f << data;
      f.close();
    }
    fs::rename(temp, out / name);
  }
  std::cout << "generated Light/Dark; variant=" << m3e::variant_name(req.variant)
            << " requested=" << produced.req_spec_num << " effective=" << produced.eff_spec_num
            << " rmcc=" << produced.rmcc_tag << " refined="
            << (produced.rmcc_light.summary.pass_refined + produced.rmcc_dark.summary.pass_refined)
            << " unsat=" << (produced.rmcc_light.summary.unsat + produced.rmcc_dark.summary.unsat)
            << '\n';
  return 0;
} catch (const std::exception& e) {
  std::cerr << e.what() << '\n';
  return 1;
}
