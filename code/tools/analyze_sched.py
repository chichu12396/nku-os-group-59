#!/usr/bin/env python3
"""Parse real sched_compare logs. No synthetic benchmark samples are created."""

import argparse
import csv
import statistics
from collections import defaultdict
from pathlib import Path

CASES = [
    'equal',
    'long_first',
    'priority',
    'late_short',
    'yield_mix',
    'idle_gap',
]


def write_csv(path, rows):
    with path.open('w', newline='', encoding='utf-8') as f:
        writer = csv.DictWriter(f, fieldnames=list(rows[0]))
        writer.writeheader()
        writer.writerows(rows)


def parse(path):
    summaries = {}
    jobs = defaultdict(dict)

    for raw in path.read_text(errors='replace').splitlines():
        line = raw.strip()

        if line.startswith('BENCH_ERROR'):
            raise ValueError(f'{path}: {line}')

        if line.startswith('BENCH_SUM,'):
            p = next(csv.reader([line]))

            if len(p) != 8:
                raise ValueError(f'{path}: malformed summary')

            key = p[1], int(p[2])

            if key in summaries:
                raise ValueError(f'{path}: repeated case {key}')

            summaries[key] = list(map(int, p[3:]))

        elif line.startswith('BENCH_JOB,'):
            p = next(csv.reader([line]))

            if len(p) != 16:
                raise ValueError(f'{path}: malformed job')

            key = p[1], int(p[2])
            job = int(p[3])

            if job in jobs[key]:
                raise ValueError(f'{path}: repeated job')

            jobs[key][job] = list(map(int, p[4:]))

    if not summaries:
        raise ValueError(f'{path}: no benchmark data')

    task_rows = []
    run_rows = []

    for (policy, case_id), summary in summaries.items():
        count, hz, start, end, switches = summary
        group = jobs[(policy, case_id)]

        if len(group) != count or end <= start or hz <= 0:
            raise ValueError(f'{path}: incomplete case {case_id}')

        local = []

        for job, values in sorted(group.items()):
            (
                pid,
                work,
                priority,
                delay,
                ye,
                arrival,
                first,
                finish,
                cpu,
                wait,
                dispatches,
                sw,
            ) = values

            if not (
                start <= arrival <= first <= finish <= end
                and cpu > 0
                and dispatches > 0
            ):
                raise ValueError(
                    f'{path}: inconsistent timing in job {job}'
                )

            ms = 1000.0 / hz

            row = dict(
                run=path.stem,
                policy=policy,
                case=CASES[case_id],
                job=job,
                pid=pid,
                work=work,
                priority=priority,
                delay_ms=delay,
                yield_every=ye,
                response_ms=(first - arrival) * ms,
                turnaround_ms=(finish - arrival) * ms,
                waiting_ms=wait * ms,
                cpu_ms=cpu * ms,
                dispatches=dispatches,
                switches=sw,
            )

            local.append(row)

        task_rows.extend(local)
        elapsed = (end - start) / hz

        run_rows.append(dict(
            run=path.stem,
            policy=policy,
            case=CASES[case_id],
            tasks=count,
            elapsed_ms=elapsed * 1000,
            avg_response_ms=statistics.mean(
                x['response_ms'] for x in local
            ),
            avg_turnaround_ms=statistics.mean(
                x['turnaround_ms'] for x in local
            ),
            avg_waiting_ms=statistics.mean(
                x['waiting_ms'] for x in local
            ),
            max_waiting_ms=max(
                x['waiting_ms'] for x in local
            ),
            throughput_jobs_s=count / elapsed,
            context_switches=switches,
            accounted_cpu_percent=(
                sum(x['cpu_ms'] for x in local) / (elapsed * 10)
            ),
        ))

    return task_rows, run_rows


def main():
    parser = argparse.ArgumentParser(description=__doc__)

    parser.add_argument('logs', nargs='+', type=Path)

    parser.add_argument(
        '--out',
        type=Path,
        default=Path('sched_results'),
    )

    parser.add_argument(
        '--plot',
        action='store_true',
        help='Requires matplotlib',
    )

    args = parser.parse_args()
    args.out.mkdir(parents=True, exist_ok=True)

    tasks = []
    runs = []

    for path in args.logs:
        task_rows, run_rows = parse(path)
        tasks.extend(task_rows)
        runs.extend(run_rows)

    write_csv(args.out / 'per_task.csv', tasks)
    write_csv(args.out / 'per_run.csv', runs)

    grouped = defaultdict(list)

    for row in runs:
        grouped[(row['case'], row['policy'])].append(row)

    metrics = [
        'avg_response_ms',
        'avg_turnaround_ms',
        'avg_waiting_ms',
        'max_waiting_ms',
        'throughput_jobs_s',
        'context_switches',
    ]

    aggregate = []

    for (case, policy), values in sorted(grouped.items()):
        row = dict(
            case=case,
            policy=policy,
            repetitions=len(values),
        )

        for metric in metrics:
            samples = [x[metric] for x in values]

            row[metric + '_mean'] = statistics.mean(samples)
            row[metric + '_sd'] = (
                statistics.stdev(samples)
                if len(samples) > 1
                else 0.0
            )

        aggregate.append(row)

    write_csv(args.out / 'aggregate.csv', aggregate)

    print(
        f'Parsed {len(args.logs)} logs, '
        f'{len(runs)} case runs, {len(tasks)} jobs.'
    )

    print(
        'case,policy,n,response_ms,turnaround_ms,'
        'waiting_ms,jobs_per_s,switches'
    )

    for row in aggregate:
        print(
            f"{row['case']},{row['policy']},"
            f"{row['repetitions']},"
            f"{row['avg_response_ms_mean']:.3f},"
            f"{row['avg_turnaround_ms_mean']:.3f},"
            f"{row['avg_waiting_ms_mean']:.3f},"
            f"{row['throughput_jobs_s_mean']:.3f},"
            f"{row['context_switches_mean']:.1f}"
        )

    if args.plot:
        import matplotlib
        matplotlib.use('Agg')
        import matplotlib.pyplot as plt

        palette = [
            '#4477AA',
            '#228833',
            '#CCBB44',
            '#AA3377',
            '#66CCEE',
        ]

        panels = [
            ('avg_response_ms', 'Response (ms)'),
            ('avg_turnaround_ms', 'Turnaround (ms)'),
            ('avg_waiting_ms', 'Ready waiting (ms)'),
            ('throughput_jobs_s', 'Throughput (jobs/s)'),
            ('context_switches', 'Context switches'),
        ]

        for case in CASES:
            rows = [
                x for x in aggregate
                if x['case'] == case
            ]

            if not rows:
                continue

            fig, axes = plt.subplots(
                1,
                len(panels),
                figsize=(15, 3.7),
                layout='constrained',
            )

            labels = [
                x['policy'].replace('_scheduler', '')
                for x in rows
            ]

            for ax, (metric, label) in zip(axes, panels):
                ax.bar(
                    range(len(rows)),
                    [x[metric + '_mean'] for x in rows],
                    yerr=[x[metric + '_sd'] for x in rows],
                    capsize=3,
                    color=[
                        palette[i % len(palette)]
                        for i in range(len(rows))
                    ],
                )

                ax.set_xticks(
                    range(len(rows)),
                    labels,
                    rotation=35,
                    ha='right',
                )

                ax.set_ylabel(label)
                ax.spines[['top', 'right']].set_visible(False)
                ax.set_axisbelow(True)
                ax.grid(axis='y', alpha=.2)

            fig.suptitle(
                case + ' (mean; error bars: sample SD)'
            )

            fig.savefig(args.out / (case + '.png'), dpi=300)
            fig.savefig(args.out / (case + '.pdf'))
            plt.close(fig)


if __name__ == '__main__':
    main()