using System.Diagnostics;
using Microsoft.Extensions.DependencyInjection;

const int iterations = 1_000_000;
const int warmupIterations = 100_000;
const int samples = 7;
const int serviceValue = 7;

using var provider = new ServiceCollection()
    .AddSingleton<Singleton>()
    .AddTransient<Transient>()
    .AddScoped<Scoped>()
    .BuildServiceProvider();
using var scope = provider.CreateScope();

Console.WriteLine("scenario,threads,operations_per_sample,median_ns_per_op");
Report<Singleton>("singleton", provider, 1);
Report<Scoped>("scoped", scope.ServiceProvider, 1);
Report<Transient>("transient_with_dependency", provider, 1);
Report<Singleton>("singleton", provider, 4);
Report<Transient>("transient_with_dependency", provider, 4);

static double TimeSample<TService>(IServiceProvider provider, int threads, int iterations)
    where TService : class, IValue
{
    using var ready = new CountdownEvent(threads);
    using var start = new ManualResetEventSlim();
    using var finished = new CountdownEvent(threads);
    var checksums = new int[threads];
    var workers = new Thread[threads];
    var started = 0;
    TimeSpan elapsed;

    try
    {
        for (int index = 0; index < threads; ++index)
        {
            int workerIndex = index;
            workers[index] = new Thread(() =>
            {
                ready.Signal();
                start.Wait();
                int checksum = 0;
                for (int iteration = 0; iteration < iterations; ++iteration)
                {
                    checksum += provider.GetRequiredService<TService>().Value;
                }
                checksums[workerIndex] = checksum;
                finished.Signal();
            });
            workers[index].Start();
            ++started;
        }

        ready.Wait();
        long began = Stopwatch.GetTimestamp();
        start.Set();
        finished.Wait();
        elapsed = Stopwatch.GetElapsedTime(began);
    }
    finally
    {
        start.Set();
        for (int index = 0; index < started; ++index)
        {
            workers[index].Join();
        }
    }

    foreach (int checksum in checksums)
    {
        if (checksum != iterations * serviceValue)
        {
            throw new InvalidOperationException("Unexpected service value");
        }
    }
    return elapsed.TotalNanoseconds / (iterations * threads);
}

static void Report<TService>(string scenario, IServiceProvider provider, int threads)
    where TService : class, IValue
{
    var warmupDuration = TimeSpan.FromMilliseconds(200);
    long warmupStart = Stopwatch.GetTimestamp();
    do
    {
        _ = TimeSample<TService>(provider, threads, warmupIterations);
    } while (Stopwatch.GetElapsedTime(warmupStart) < warmupDuration);

    var timings = new double[samples];
    for (int index = 0; index < timings.Length; ++index)
    {
        timings[index] = TimeSample<TService>(provider, threads, iterations);
    }
    Array.Sort(timings);
    Console.WriteLine(FormattableString.Invariant($"{scenario},{threads},{threads * iterations},{timings[samples / 2]:F1}"));
}

interface IValue
{
    int Value { get; }
}

sealed class Singleton : IValue
{
    public int Value { get; } = 7;
}

sealed class Scoped : IValue
{
    public int Value { get; } = 7;
}

sealed class Transient : IValue
{
    private readonly Singleton dependency;

    public Transient(Singleton dependency)
    {
        this.dependency = dependency;
    }

    public int Value => dependency.Value;
}
