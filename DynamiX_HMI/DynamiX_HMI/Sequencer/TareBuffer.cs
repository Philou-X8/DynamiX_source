namespace DynamiX_HMI.Sequencer
{
    /// <summary>
    /// The last few seconds of the load cell's force (raw counts), from the ESP's live data, so the TAR button can
    /// answer at once with the average of what was read just before the click. The caller only feeds it while the
    /// machine is idle (nothing turning), and clears it otherwise: what is in it is a still load cell.
    /// Everything runs on the UI thread.
    /// </summary>
    internal class TareBuffer
    {
        public const double WindowS = 5.0;   // the average covers up to this much of the latest readings
        public const double MinSpanS = 2.0;  // fewer seconds than this are not enough for a tare

        private readonly Queue<(double time, int force)> readings = new Queue<(double, int)>();

        public int Count => readings.Count;

        /// <summary> A reading at 'timeS' (any clock, in seconds, increasing). Drops what is older than the window. </summary>
        public void Add(double timeS, int rawForce)
        {
            readings.Enqueue((timeS, rawForce));
            while (readings.Count > 0 && readings.Peek().time < timeS - WindowS)
            {
                readings.Dequeue();
            }
        }

        public void Clear()
        {
            readings.Clear();
        }

        /// <summary>
        /// Mean and standard deviation (raw counts) of the readings in the buffer, and how many seconds they cover.
        /// False when they cover less than MinSpanS.
        /// </summary>
        public bool TryGet(out double mean, out double sigma, out int count, out double spanS)
        {
            mean = sigma = spanS = 0;
            count = readings.Count;
            if (count < 2)
            {
                return false;
            }
            spanS = readings.Last().time - readings.Peek().time;
            if (spanS < MinSpanS)
            {
                return false;
            }
            double sum = 0;
            foreach ((double _, int force) in readings)
            {
                sum += force;
            }
            mean = sum / count;
            double squares = 0;
            foreach ((double _, int force) in readings)
            {
                squares += (force - mean) * (force - mean);
            }
            sigma = Math.Sqrt(squares / count);
            return true;
        }
    }
}
