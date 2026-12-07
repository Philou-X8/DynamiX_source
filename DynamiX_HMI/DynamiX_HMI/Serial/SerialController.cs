using System;
using System.Collections.Generic;
using System.IO.Ports;
using System.Linq;
using System.Text;
using System.Threading.Tasks;
using static System.Runtime.InteropServices.JavaScript.JSType;

namespace DynamiX_HMI.Serial
{
    public class SerialController
    {
        private DynoPort sPort;
        private SerialDecoder serialDecoder;

        private string port;
        private int baud;

        private Action<List<DataPointRaw>>? guiPointsHandle;
        private Action<CommandPacket>? guiCommandHandle;

        // Environment.TickCount64 of the last complete frame (data or command) from the ESP. Written by the
        // serial thread, read by the UI thread's heartbeat timer.
        private long lastHeardMs;

        // The port itself stopped working (the ESP32 was unplugged): a write or a read failed. Raised once per
        // connection, from whichever thread noticed first. Not raised after a Disconnect the user asked for.
        // A port that is only quiet is not this: that is the silence timer's job (SilenceMs).
        public event Action<string>? LinkLost;
        private int linkLostRaised;
        private volatile bool closedOnPurpose = true;
        private Task? pendingClose; // DropDeadPort's Close, still running

        private Action<string>? guiDelegate; // old
        private Action<List<int>>? guiDelegateList; // old

        public SerialController()
        {
            port = "COM4";
            baud = 115200;

            sPort = new DynoPort(port, baud);
            sPort.WriteTimeout = 500;
            sPort.ReadTimeout = 500;
            //sPort.DataReceived += SerialDataHandle;
            sPort.DataReceived += HandleSerialData;

            serialDecoder = new SerialDecoder();

        }

        public bool IsConnected()
        {
            return sPort.IsOpen;
        }

        /// <summary>
        /// Milliseconds since the last complete frame came from the ESP (it sends live data every
        /// 200 ms, in every state). Counts from the moment the port was opened until the first one.
        /// </summary>
        public long SilenceMs => Environment.TickCount64 - Interlocked.Read(ref lastHeardMs);

        private void MarkHeard()
        {
            Interlocked.Exchange(ref lastHeardMs, Environment.TickCount64);
        }

        public bool TryGetName(out string name)
        {
            // Not while it is being closed (Disconnect, or a lost link whose port is still closing)
            if (!closedOnPurpose && sPort.IsOpen)
            {
                name = sPort.PortName;
                return true;
            }
            name = "";
            return false;
        }

        public bool Connect(string a_port, int a_baud, out string msg)
        {
            msg = "";
            bool ret = false;

            try
            {
                pendingClose?.Wait(2000); // the port of a lost link is still being closed
                if (!DynoPort.PortExists(a_port))
                {
                    // TODO: Check emp

                    msg = "port '" + a_port + "' doesn't exist";
                    ret = false;
                    return ret;
                }
                if (sPort.IsOpen)
                {
                    closedOnPurpose = true; // the read in progress fails: not a lost link
                    sPort.Close();
                }

                sPort.PortName = a_port;
                sPort.BaudRate = a_baud;

                sPort.Open();
                if (sPort.IsOpen)
                {
                    Interlocked.Exchange(ref linkLostRaised, 0);
                    closedOnPurpose = false;
                    sPort.ReadExisting(); // flush buffer
                    MarkHeard();
                }
                //CallGuiHandle(new CommandPacket(CommandFlags.GUI_check_connection, ""));
                //SendGuiCommand(new CommandPacket(CommandFlags.GUI_check_connection, ""));
                //sPort.ReadExisting(); // flush buffer
            }
            catch (UnauthorizedAccessException ex)
            {
                msg = "Access denied";
                ret = false;
            }
            catch (SimulatorUnavailableException ex)
            {
                msg = ex.Message;
                ret = false;
            }
            catch (Exception ex)
            {
                msg = "Exception caught";
                ret = false;
            }

            if (sPort.IsOpen)
            {
                msg = a_port + " Connected";
                ret = true;
            }

            return ret;
        }

        public bool Disconnect(out string msg)
        {
            msg = "";
            try
            {
                if (sPort.IsOpen)
                {
                    closedOnPurpose = true;
                    DiscardInput();
                    sPort.Close();
                    msg = "Disconnected";
                }
                else
                {
                    msg = "Nothing connected";
                }
                return true;
            }
            catch
            {
                msg = "Exception caugh";
                return false;
            }
        }

        // Throws when the device is gone; that must not stop the port from being closed after it.
        private void DiscardInput()
        {
            try
            {
                sPort.ReadExisting();
            }
            catch
            {
            }
        }

        /// <summary>
        /// The link is gone (the ESP32 was unplugged or stopped answering): close the port without waiting for it.
        /// Closing a USB serial port whose device has disappeared can block for a long time, and this is called
        /// on the UI thread. The next Connect waits for it to finish.
        /// </summary>
        public void DropDeadPort()
        {
            closedOnPurpose = true;
            DynoPort port = sPort;
            pendingClose = Task.Run(() =>
            {
                try
                {
                    port.Close();
                }
                catch
                {
                }
            });
        }

        // Tells the owner once that the port stopped working. Ignored while we close it ourselves.
        private void ReportLinkLost(Exception ex)
        {
            if (closedOnPurpose || Interlocked.Exchange(ref linkLostRaised, 1) != 0)
            {
                return;
            }
            LinkLost?.Invoke("Serial port error (" + ex.GetType().Name + "): " + ex.Message);
        }

        // What a port whose device was unplugged throws (or one that was closed under us).
        private static bool IsPortGone(Exception ex)
        {
            return ex is IOException || ex is UnauthorizedAccessException || ex is InvalidOperationException;
        }

        public string Disconnect()
        {
            try
            {
                if (sPort.IsOpen)
                {
                    closedOnPurpose = true;
                    DiscardInput();
                    sPort.Close();
                    CallGuiHandle(new CommandPacket(CommandFlags.GUI_disconnected, "Machine Disconnected"));
                }
                return "Disconnected";
            }
            catch
            {
                return "Exception caugh";
            }
        }



        //---------------------------------------------------
        // UI interface and communication
        //---------------------------------------------------
        public void SetGuiHandle(Action<List<DataPointRaw>> pointDelegate)
        {
            guiPointsHandle = pointDelegate;
        }
        public void SetGuiHandle(Action<List<DataPointRaw>> pointDelegate, Action<CommandPacket> commandDelegate)
        {
            guiPointsHandle = pointDelegate;
            guiCommandHandle = commandDelegate;
        }
        private void CallGuiHandle(List<DataPointRaw> points)
        {
            // the Invoke DOESN'T switch the context to the delegate's thread
            guiPointsHandle?.Invoke(points);
            // the ?.Invoke lets me do a null check, it does not switch thread
        }
        private void CallGuiHandle(CommandPacket command)
        {
            // the ?.Invoke lets me do a null check, it does not switch thread
            guiCommandHandle?.Invoke(command);
        }
        public void SendGuiCommand(CommandPacket command)
        {
            // TODO: process the command types (flag)
            CallSerialHandle(command);
        }
        //---------------------------------------------------
        // Serial interface and communication
        //---------------------------------------------------
        private void CallSerialHandle(string payload)
        {
            if (sPort.IsOpen)
            {
                try
                {
                    //byte[] = serialDecoder.EncodeCommand();
                    sPort.Write(payload);
                }
                catch (Exception ex) when (IsPortGone(ex))
                {
                    ReportLinkLost(ex);
                }
                catch { }
            }
        }
        private void CallSerialHandle(CommandPacket command)
        {
            if (sPort.IsOpen)
            {
                try
                {
                    byte[] payload = serialDecoder.EncodeCommand(command);
                    sPort.Write(payload, 0, payload.Length);
                }
                catch (Exception ex) when (IsPortGone(ex))
                {
                    ReportLinkLost(ex);
                }
                catch { }
            }
        }
        public void HandleSerialData(object? sender, EventArgs e)
        {
            if(!sPort.IsOpen)
            {
                // idk how we got here but something went wrong
                CallGuiHandle( new CommandPacket(
                    CommandFlags.ESP_error, 
                    "HandleSerialData called but no serial port"));
                return;
            }

            try
            {
                int readSize = sPort.BytesToRead;
                if (readSize <= 0)
                {
                    return; // wait until there's more to read
                }
                byte[] arr = new byte[readSize];
                sPort.Read(arr, 0, readSize);

                serialDecoder.Decode(arr);
                if (serialDecoder.TryGetPoints(out List<DataPointRaw> points))
                {
                    MarkHeard();
                    CallGuiHandle(points);
                }
                // one read can contain several commands, hand them over in order
                while (serialDecoder.TryGetCommand(out CommandPacket command))
                {
                    MarkHeard();
                    CallGuiHandle(command);
                }
            }
            catch (Exception ex) when (IsPortGone(ex))
            {
                ReportLinkLost(ex);
            }
            catch (Exception ex)
            {
                CallGuiHandle(new CommandPacket(
                    CommandFlags.ESP_error,
                    "HandleSerialData error: " + ex.Message));
            }
            

            // Testing code
            //if (arr[0] == '\n')
            //if (arr.ToList().Contains((byte)'\n'))
            //{
            //    CallGuiHandle(new List<DataPoint>{new DataPoint(testCounter, readSize, readSize) } );
            //    testCounter++;
            //}
        }
        //private int testCounter = 0;

    }
}
