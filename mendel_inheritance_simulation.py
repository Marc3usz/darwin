#!/usr/bin/env python3
"""
Samodzielna symulacja dziedziczenia mendlowskiego.

Skrypt uruchamia wiele pod-symulacji opartych na prawach Mendla: segregacji,
dominacji i niezależnej segregacji cech. Każdy scenariusz zapisuje osobny
wykres SVG porównujący wynik symulacji z wartością oczekiwaną. Skrypt używa
tylko standardowej biblioteki Pythona.

Użycie:
    python mendel_inheritance_simulation.py
    python mendel_inheritance_simulation.py --offspring 20000 --seed 7
"""

from __future__ import annotations

import argparse
import html
import random
import textwrap
import webbrowser
from collections import Counter
from dataclasses import dataclass
from itertools import product
from pathlib import Path
from typing import Callable, Dict, Iterable, List, Optional, Tuple


AllelePair = Tuple[str, str]
Genotype = Dict[str, AllelePair]
PhenotypeFunction = Callable[[Genotype, "Scenario"], str]


@dataclass
class Scenario:
    title: str
    slug: str
    parent1: Genotype
    parent2: Genotype
    trait_labels: Dict[str, Tuple[str, str]]
    description: str
    plot_mode: str = "phenotype"
    phenotype_function: Optional[PhenotypeFunction] = None


def canonical_locus(alleles: Iterable[str]) -> AllelePair:
    ordered = sorted(alleles, key=lambda allele: (allele.islower(), allele))
    return ordered[0], ordered[1]


def scenario_genes(scenario: Scenario) -> List[str]:
    genes = list(scenario.parent1.keys())
    missing = [gene for gene in genes if gene not in scenario.parent2]
    if missing:
        raise ValueError(f"Rodzic 2 nie ma genów: {', '.join(missing)}")
    return genes


def genotype_label(genotype: Genotype, genes: Iterable[str]) -> str:
    return " ".join("".join(genotype[gene]) for gene in genes)


def has_dominant_allele(locus: AllelePair) -> bool:
    return any(allele.isupper() for allele in locus)


def complete_dominance_label(genotype: Genotype, scenario: Scenario) -> str:
    parts = []
    for gene in scenario_genes(scenario):
        dominant_label, recessive_label = scenario.trait_labels[gene]
        parts.append(dominant_label if has_dominant_allele(genotype[gene]) else recessive_label)
    return " ".join(parts)


def recessive_carrier_label(genotype: Genotype, scenario: Scenario) -> str:
    gene = scenario_genes(scenario)[0]
    label = genotype_label(genotype, [gene])
    return {
        "CC": "Zdrowy bez nosicielstwa",
        "Cc": "Nosiciel",
        "cc": "Chory recesywny",
    }[label]


def category_label(genotype: Genotype, scenario: Scenario) -> str:
    genes = scenario_genes(scenario)
    if scenario.plot_mode == "genotype":
        return genotype_label(genotype, genes)
    if scenario.phenotype_function is not None:
        return scenario.phenotype_function(genotype, scenario)
    return complete_dominance_label(genotype, scenario)


def random_gamete(parent: Genotype, genes: List[str], rng: random.Random) -> Tuple[str, ...]:
    return tuple(rng.choice(parent[gene]) for gene in genes)


def gamete_distribution(parent: Genotype, genes: List[str]) -> Dict[Tuple[str, ...], float]:
    raw = Counter(product(*(parent[gene] for gene in genes)))
    total = sum(raw.values())
    return {gamete: count / total for gamete, count in raw.items()}


def child_from_gametes(genes: List[str], gamete1: Tuple[str, ...], gamete2: Tuple[str, ...]) -> Genotype:
    return {gene: canonical_locus((gamete1[index], gamete2[index])) for index, gene in enumerate(genes)}


def expected_distribution(scenario: Scenario) -> Dict[str, float]:
    genes = scenario_genes(scenario)
    parent1_gametes = gamete_distribution(scenario.parent1, genes)
    parent2_gametes = gamete_distribution(scenario.parent2, genes)

    expected: Counter[str] = Counter()
    for gamete1, probability1 in parent1_gametes.items():
        for gamete2, probability2 in parent2_gametes.items():
            child = child_from_gametes(genes, gamete1, gamete2)
            expected[category_label(child, scenario)] += probability1 * probability2

    return dict(expected)


def simulate_offspring(scenario: Scenario, offspring_count: int, rng: random.Random) -> Counter[str]:
    genes = scenario_genes(scenario)
    observed: Counter[str] = Counter()

    for _ in range(offspring_count):
        gamete1 = random_gamete(scenario.parent1, genes, rng)
        gamete2 = random_gamete(scenario.parent2, genes, rng)
        child = child_from_gametes(genes, gamete1, gamete2)
        observed[category_label(child, scenario)] += 1

    return observed


def ordered_categories(expected: Dict[str, float], observed: Counter[str]) -> List[str]:
    categories = set(expected) | set(observed)
    return sorted(categories, key=lambda label: (-expected.get(label, 0.0), label))


def plot_scenario(
    scenario: Scenario,
    scenario_number: int,
    observed: Counter[str],
    expected: Dict[str, float],
    offspring_count: int,
    output_dir: Path,
    show: bool,
):
    categories = ordered_categories(expected, observed)
    observed_percent = [observed[category] * 100.0 / offspring_count for category in categories]
    expected_percent = [expected.get(category, 0.0) * 100.0 for category in categories]
    max_percent = max(observed_percent + expected_percent + [1.0])
    max_error = max(
        abs(observed_value - expected_value)
        for observed_value, expected_value in zip(observed_percent, expected_percent)
    )

    width = max(900, 420 + len(categories) * 118)
    height = 650
    left = 86
    right = 42
    top = 118
    bottom = 178
    plot_width = width - left - right
    plot_height = height - top - bottom
    baseline = top + plot_height
    group_width = plot_width / max(1, len(categories))
    bar_width = min(34.0, group_width * 0.28)

    target_axis_max = max_percent * 1.15
    axis_max = 100.0
    for candidate in (10.0, 25.0, 50.0, 75.0, 100.0):
        if target_axis_max <= candidate:
            axis_max = candidate
            break

    def scale_y(percent: float) -> float:
        return baseline - (percent / axis_max) * plot_height

    def escape(value: object) -> str:
        return html.escape(str(value), quote=True)

    title = f"{scenario_number}. {scenario.title}"
    description_lines = textwrap.wrap(scenario.description, width=130)
    svg: List[str] = [
        f'<svg xmlns="http://www.w3.org/2000/svg" width="{width}" height="{height}" viewBox="0 0 {width} {height}">',
        '<rect width="100%" height="100%" fill="#FFFFFF"/>',
        f'<text x="{left}" y="38" font-family="Arial, sans-serif" font-size="22" font-weight="700" fill="#222222">{escape(title)}</text>',
    ]

    for line_index, line in enumerate(description_lines[:2]):
        svg.append(
            f'<text x="{left}" y="{66 + line_index * 18}" font-family="Arial, sans-serif" font-size="13" fill="#555555">{escape(line)}</text>'
        )

    legend_x = width - right - 260
    svg.extend(
        [
            f'<rect x="{legend_x}" y="28" width="14" height="14" fill="#4E79A7"/>',
            f'<text x="{legend_x + 22}" y="40" font-family="Arial, sans-serif" font-size="13" fill="#333333">Wynik symulacji</text>',
            f'<rect x="{legend_x}" y="50" width="14" height="14" fill="#F28E2B" opacity="0.82"/>',
            f'<text x="{legend_x + 22}" y="62" font-family="Arial, sans-serif" font-size="13" fill="#333333">Wartość oczekiwana Mendla</text>',
            f'<text x="{legend_x}" y="86" font-family="Arial, sans-serif" font-size="12" fill="#333333">n = {offspring_count:,}; maks. błąd = {max_error:.2f} p.p.</text>',
        ]
    )

    for tick in range(6):
        value = axis_max * tick / 5
        y = scale_y(value)
        svg.extend(
            [
                f'<line x1="{left}" y1="{y:.2f}" x2="{width - right}" y2="{y:.2f}" stroke="#E6E6E6" stroke-width="1"/>',
                f'<text x="{left - 12}" y="{y + 4:.2f}" text-anchor="end" font-family="Arial, sans-serif" font-size="12" fill="#666666">{value:.0f}%</text>',
            ]
        )

    svg.extend(
        [
            f'<line x1="{left}" y1="{top}" x2="{left}" y2="{baseline}" stroke="#333333" stroke-width="1.2"/>',
            f'<line x1="{left}" y1="{baseline}" x2="{width - right}" y2="{baseline}" stroke="#333333" stroke-width="1.2"/>',
            f'<text x="22" y="{top + plot_height / 2}" transform="rotate(-90 22 {top + plot_height / 2})" text-anchor="middle" font-family="Arial, sans-serif" font-size="13" fill="#333333">Udział potomstwa (%)</text>',
        ]
    )

    for index, category in enumerate(categories):
        center = left + group_width * (index + 0.5)
        observed_y = scale_y(observed_percent[index])
        expected_y = scale_y(expected_percent[index])
        observed_height = baseline - observed_y
        expected_height = baseline - expected_y
        observed_x = center - bar_width - 3
        expected_x = center + 3

        svg.extend(
            [
                f'<rect x="{observed_x:.2f}" y="{observed_y:.2f}" width="{bar_width:.2f}" height="{observed_height:.2f}" fill="#4E79A7"/>',
                f'<rect x="{expected_x:.2f}" y="{expected_y:.2f}" width="{bar_width:.2f}" height="{expected_height:.2f}" fill="#F28E2B" opacity="0.82"/>',
                f'<text x="{observed_x + bar_width / 2:.2f}" y="{observed_y - 5:.2f}" text-anchor="middle" font-family="Arial, sans-serif" font-size="10" fill="#4E79A7">{observed_percent[index]:.1f}</text>',
                f'<text x="{expected_x + bar_width / 2:.2f}" y="{expected_y - 5:.2f}" text-anchor="middle" font-family="Arial, sans-serif" font-size="10" fill="#B65F00">{expected_percent[index]:.1f}</text>',
                f'<text x="{center:.2f}" y="{baseline + 18}" transform="rotate(-28 {center:.2f} {baseline + 18})" text-anchor="end" font-family="Arial, sans-serif" font-size="12" fill="#333333">{escape(category)}</text>',
            ]
        )

    svg.append("</svg>")

    path = output_dir / f"{scenario_number:02d}_{scenario.slug}.svg"
    path.write_text("\n".join(svg), encoding="utf-8")

    if show:
        webbrowser.open(path.resolve().as_uri())

    return path


def build_scenarios() -> List[Scenario]:
    return [
        Scenario(
            title="Krzyżówka czystych linii: TT x tt",
            slug="true_breeding_tallness",
            parent1={"T": ("T", "T")},
            parent2={"T": ("t", "t")},
            trait_labels={"T": ("Wysoki", "Niski")},
            description="Prawo dominacji: całe pokolenie F1 jest heterozygotyczne i wykazuje dominujący fenotyp wysokiego wzrostu.",
        ),
        Scenario(
            title="Krzyżówka monohybrydowa, fenotyp: Tt x Tt",
            slug="monohybrid_phenotype_tallness",
            parent1={"T": ("T", "t")},
            parent2={"T": ("T", "t")},
            trait_labels={"T": ("Wysoki", "Niski")},
            description="Prawo segregacji przy pełnej dominacji przewiduje stosunek fenotypów 3 wysokie : 1 niskie.",
        ),
        Scenario(
            title="Krzyżówka monohybrydowa, genotyp: Tt x Tt",
            slug="monohybrid_genotype_tallness",
            parent1={"T": ("T", "t")},
            parent2={"T": ("T", "t")},
            trait_labels={"T": ("Wysoki", "Niski")},
            description="Ta sama krzyżówka monohybrydowa ujawnia ukryty stosunek genotypów 1 TT : 2 Tt : 1 tt.",
            plot_mode="genotype",
        ),
        Scenario(
            title="Krzyżówka testowa: Tt x tt",
            slug="test_cross_tallness",
            parent1={"T": ("T", "t")},
            parent2={"T": ("t", "t")},
            trait_labels={"T": ("Wysoki", "Niski")},
            description="Heterozygota skrzyżowana z homozygotą recesywną daje stosunek 1 wysoki : 1 niski.",
        ),
        Scenario(
            title="Krzyżówka wsteczna, genotyp: Tt x TT",
            slug="backcross_genotype_tallness",
            parent1={"T": ("T", "t")},
            parent2={"T": ("T", "T")},
            trait_labels={"T": ("Wysoki", "Niski")},
            description="Krzyżówka wsteczna z rodzicem dominującym daje tylko fenotyp dominujący, ale genotypy dzielą się 1 TT : 1 Tt.",
            plot_mode="genotype",
        ),
        Scenario(
            title="Dziedziczenie autosomalne recesywne: Cc x Cc",
            slug="recessive_carrier_cross",
            parent1={"C": ("C", "c")},
            parent2={"C": ("C", "c")},
            trait_labels={"C": ("Zdrowy", "Chory")},
            description="Cecha recesywna podlega segregacji: 1 zdrowy bez nosicielstwa : 2 nosicieli : 1 chory potomek.",
            phenotype_function=recessive_carrier_label,
        ),
        Scenario(
            title="Krzyżówka dihybrydowa, fenotyp: YyRr x YyRr",
            slug="dihybrid_phenotype_seed_traits",
            parent1={"Y": ("Y", "y"), "R": ("R", "r")},
            parent2={"Y": ("Y", "y"), "R": ("R", "r")},
            trait_labels={"Y": ("Żółte", "Zielone"), "R": ("Gładkie", "Pomarszczone")},
            description="Niezależna segregacja koloru i kształtu nasion przewiduje klasyczny stosunek fenotypów 9:3:3:1.",
        ),
        Scenario(
            title="Krzyżówka testowa dihybrydowa: YyRr x yyrr",
            slug="dihybrid_test_cross_seed_traits",
            parent1={"Y": ("Y", "y"), "R": ("R", "r")},
            parent2={"Y": ("y", "y"), "R": ("r", "r")},
            trait_labels={"Y": ("Żółte", "Zielone"), "R": ("Gładkie", "Pomarszczone")},
            description="Krzyżówka testowa podwójnej heterozygoty daje równe klasy 1:1:1:1, jeśli geny dziedziczą się niezależnie.",
        ),
        Scenario(
            title="Mieszana krzyżówka dihybrydowa: YyRr x Yyrr",
            slug="mixed_dihybrid_seed_traits",
            parent1={"Y": ("Y", "y"), "R": ("R", "r")},
            parent2={"Y": ("Y", "y"), "R": ("r", "r")},
            trait_labels={"Y": ("Żółte", "Zielone"), "R": ("Gładkie", "Pomarszczone")},
            description="Jeden locus jest heterozygotyczny u obojga rodziców, a drugi tylko u jednego, co daje stosunek 3:3:1:1.",
        ),
        Scenario(
            title="Krzyżówka trihybrydowa, fenotyp: YyRrPp x YyRrPp",
            slug="trihybrid_phenotype_three_traits",
            parent1={"Y": ("Y", "y"), "R": ("R", "r"), "P": ("P", "p")},
            parent2={"Y": ("Y", "y"), "R": ("R", "r"), "P": ("P", "p")},
            trait_labels={"Y": ("Żółte", "Zielone"), "R": ("Gładkie", "Pomarszczone"), "P": ("Fioletowe", "Białe")},
            description="Trzy niezależnie segregujące heterozygotyczne loci rozszerzają wzorzec dihybrydowy do ośmiu klas fenotypów.",
        ),
        Scenario(
            title="Krzyżówka testowa trihybrydowa: YyRrPp x yyrrpp",
            slug="trihybrid_test_cross_three_traits",
            parent1={"Y": ("Y", "y"), "R": ("R", "r"), "P": ("P", "p")},
            parent2={"Y": ("y", "y"), "R": ("r", "r"), "P": ("p", "p")},
            trait_labels={"Y": ("Żółte", "Zielone"), "R": ("Gładkie", "Pomarszczone"), "P": ("Fioletowe", "Białe")},
            description="Trzylocusowa krzyżówka testowa powinna dawać osiem klas fenotypowych z równym prawdopodobieństwem.",
        ),
        Scenario(
            title="Siatka genotypów dihybrydowych: YyRr x YyRr",
            slug="dihybrid_genotype_grid",
            parent1={"Y": ("Y", "y"), "R": ("R", "r")},
            parent2={"Y": ("Y", "y"), "R": ("R", "r")},
            trait_labels={"Y": ("Żółte", "Zielone"), "R": ("Gładkie", "Pomarszczone")},
            description="Wykres genotypów zamiast fenotypów pokazuje stosunek 1:2:1 w każdym locus pomnożony przez siebie.",
            plot_mode="genotype",
        ),
    ]


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description="Uruchamia samodzielne symulacje dziedziczenia mendlowskiego i zapisuje wykresy.")
    parser.add_argument("--offspring", type=int, default=10000, help="Liczba potomków symulowanych w każdym scenariuszu.")
    parser.add_argument("--seed", type=int, default=42, help="Ziarno losowe dla powtarzalnych wyników.")
    parser.add_argument("--outdir", type=Path, default=Path("mendel_plots"), help="Katalog na wygenerowane wykresy SVG.")
    parser.add_argument("--show", action="store_true", help="Otwórz każdy wygenerowany plik SVG w domyślnej przeglądarce.")
    return parser.parse_args()


def main() -> None:
    args = parse_args()
    if args.offspring <= 0:
        raise SystemExit("--offspring musi być większe od zera")

    rng = random.Random(args.seed)
    scenarios = build_scenarios()
    args.outdir.mkdir(parents=True, exist_ok=True)

    written_paths = []
    for scenario_number, scenario in enumerate(scenarios, start=1):
        observed = simulate_offspring(scenario, args.offspring, rng)
        expected = expected_distribution(scenario)
        path = plot_scenario(scenario, scenario_number, observed, expected, args.offspring, args.outdir, args.show)
        written_paths.append(path)

    print(f"Wygenerowano {len(written_paths)} wykresów symulacji mendlowskiej w {args.outdir.resolve()}")
    for path in written_paths:
        print(f"- {path}")


if __name__ == "__main__":
    main()
