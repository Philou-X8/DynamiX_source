using System;
using System.Collections.Generic;
using System.ComponentModel;
using System.Data;
using System.Drawing;
using System.IO.Ports;
using System.Linq;
using System.Text;
using System.Threading.Tasks;
using System.Windows.Forms;
using System.Xml.Linq;

namespace DynamiX_HMI.Serial
{
    public partial class SerialPanel : UserControl
    {
        private SerialController? serialPort;
        private Action<CommandPacket>? guiCommandHandle;

        private List<string> listCom;
        private List<string> listBaud;

        private int sizeX;
        private int sizeY;

        private System.Windows.Forms.Timer connectionTimer;


        public SerialPanel()
        {
            InitializeComponent();
            messageSatus.Text = "";

            listCom = SerialPort.GetPortNames().ToList();
            listBaud = new List<string>()
            {
                "9600",
                "38400",
                "57600",
                "115200",
            };

            //sizeX = this.MinimumSize.Width;
            //sizeY = this.MinimumSize.Height;

            sizeX = this.Size.Width;
            sizeY = this.Size.Height;

            connectionTimer = new System.Windows.Forms.Timer();
            connectionTimer.Interval = 2000; // in ms
            connectionTimer.Tick += new EventHandler(ConnectionTimeout);

            // plug the machine in while the panel is open: the list is up to date when it is opened
            comboBoxCom.DropDown += (s, e) => RefreshPorts();
        }

        public void BindSerialController(SerialController controller)
        {
            serialPort = controller;
            RefreshUI();
        }
        public void SetGuiHandle(Action<CommandPacket> commandDelegate)
        {
            guiCommandHandle = commandDelegate;
        }
        private void CallGuiHandle(CommandPacket command)
        {
            // the ?.Invoke lets me do a null check, it does not switch thread
            guiCommandHandle?.Invoke(command);
        }


        public void OpenPanel()
        {
            this.MinimumSize = new Size(sizeX, sizeY);
            this.Size = new Size(sizeX, sizeY);
            //layoutGrid.Show();
            //layoutGrid.Size = new Size(sizeX, sizeY);
            RefreshUI();
            this.Show();
        }
        public void HidePanel()
        {
            //layoutGrid.Hide();
            this.MinimumSize = new Size(0, 0);
            this.Size = new Size(0, 0);
            this.Hide();
        }

        /// <summary>
        /// Refills the port list. The selection stays on the port the operator picked if it is still
        /// there, else the connected port, else the last port of the list: the machine is almost always
        /// the last device plugged in, so Connect works right away.
        /// </summary>
        private void RefreshPorts()
        {
            string wanted = comboBoxCom.Text;
            string connected = "";
            if (serialPort?.TryGetName(out connected) ?? false)
            {
                wanted = connected;
            }

            // the simulator first, then the COM ports in number order
            listCom = new List<string> { DynoPort.SimulatorName };
            listCom.AddRange(SerialPort.GetPortNames().OrderBy(PortNumber).ThenBy(p => p, StringComparer.Ordinal));

            // untouched list: leave it alone (an open drop-down flickers when its items are replaced)
            if (!comboBoxCom.Items.Cast<object>().Select(o => o.ToString()).SequenceEqual(listCom))
            {
                comboBoxCom.Items.Clear();
                comboBoxCom.Items.AddRange(listCom.ToArray());
            }

            int index = listCom.IndexOf(wanted);
            if (index < 0)
            {
                index = listCom.Count - 1; // -1 (nothing selected) when there is no port at all
            }
            comboBoxCom.SelectedIndex = index;
        }

        /// <summary> "COM12" -> 12, so COM10 sorts after COM9. </summary>
        private static int PortNumber(string port)
        {
            return port.Length > 3 && int.TryParse(port.AsSpan(3), out int n) ? n : int.MaxValue;
        }

        private void RefreshUI()
        {
            try
            {
                RefreshPorts();

                comboBoxBaud.Items.Clear();
                comboBoxBaud.Items.AddRange(listBaud.ToArray());
                comboBoxBaud.SelectedIndex = comboBoxBaud.Items.IndexOf("115200"); // matches the ESP firmware
            } 
            catch
            {

            }

            //if (isConnected)
            //{
            //    messageSatus.Text = "Connected";
            //}
            //else
            //{
            //    messageSatus.Text = "Not Connected";
            //}
        }


        private void ButtonConnect_Click(object sender, EventArgs e)
        {
            string comPort = "COM4";
            int baudRate = 115200;

            comPort = comboBoxCom.Text;
            if(comboBoxCom.Text.Length <= 0 || comboBoxCom.Text == "")
            {
                // no COM port selected
                return;
            }

            try
            {
                baudRate = int.Parse(comboBoxBaud.Text);
            }
            catch
            {
                baudRate = 115200;
            }


            if (serialPort == null)
            {
                messageSatus.Text = "no SerialController";
            }
            else if(serialPort.TryGetName(out string currentPort))
            {
                // Already connected (or connecting): the same port is a no-op, another one is a port switch,
                // so the operator can try another port when the first was the wrong device. To reconnect to
                // the same port, disconnect first.
                // TryGetName is only true for a port that is open and wasn't closed on purpose, so
                // currentPort is the port in use.
                if(currentPort == comPort)
                {
                    messageSatus.Text = currentPort + " already connected";
                }
                else
                {
                    // Connect() closes the old port itself. The machine goes through Disconnected (a run in
                    // progress ends, the handshake timer stops) before the handshake on the new port: the
                    // handshake is only accepted from Disconnected. The two commands are handled in order.
                    bool switched = serialPort.Connect(comPort, baudRate, out string msg);
                    messageSatus.Text = msg;
                    if(switched)
                    {
                        CallGuiHandle(new CommandPacket(CommandFlags.GUI_disconnected, "Switching to " + comPort));
                        CallGuiHandle(new CommandPacket(CommandFlags.GUI_check_connection, msg));
                    }
                    else if(!serialPort.TryGetName(out _))
                    {
                        // The old port was closed and the new one wouldn't open: nothing to be connected to.
                        // (A new port that doesn't exist is refused before the old one is touched: that
                        // connection carries on, and only the message says why.)
                        CallGuiHandle(new CommandPacket(CommandFlags.GUI_disconnected, "Connection failed: " + msg));
                    }
                }
            }
            else if (serialPort.Connect(comPort, baudRate, out string msg))
            {
                // serial port connected, send validation ping
                messageSatus.Text = msg;
                CallGuiHandle(new CommandPacket(CommandFlags.GUI_check_connection, msg));
                // connectionTimer.Start(); // MasterForm.EnterStateConnecting() triggers StartConnectionTimeout()
            }
            else
            {
                // failed to connect
                messageSatus.Text = msg;
                CallGuiHandle(new CommandPacket(CommandFlags.GUI_disconnected, "Connection failed: " + msg));
            }

            /*
            string comPort = "COM4";
            int baudRate = 115200;

            comPort = comboBoxCom.Text;
            try
            {
                baudRate = int.Parse(comboBoxBaud.Text);
            }
            catch
            {
                baudRate = 115200;
            }

            string ret = messageSatus.Text;
            ret = serialPort?.Connect(comPort, baudRate) ?? "no Controller";
            messageSatus.Text = ret;
            */
        }

        private void ButtonDisconnect_Click(object sender, EventArgs e)
        {
            connectionTimer.Stop();

            string ret = messageSatus.Text;
            ret = serialPort?.Disconnect() ?? ret;
            messageSatus.Text = ret;
        }

        private void ConnectionTimeout(object sender, EventArgs e)
        {
            connectionTimer.Stop();

            if (serialPort?.TryGetName(out string portName) ?? false)
            {
                serialPort?.Disconnect();
                messageSatus.Text = portName + " Bad device";
            }
            else
            {
                serialPort?.Disconnect();
                messageSatus.Text = "Bad device";
            }

            //CallGuiHandle(new CommandPacket(CommandFlags.GUI_disconnected, "Connection handshake failed"));
        }
        /// <summary> A handshake is under way (the ESP lost the link, or the user just connected): give it 2 s. </summary>
        public void StartConnectionTimeout()
        {
            connectionTimer.Stop();
            connectionTimer.Start();
        }

        /// <summary> The ESP stopped answering and the port was closed. </summary>
        public void ConnectionLost(string message)
        {
            connectionTimer.Stop();
            messageSatus.Text = message;
        }

        public void ConnectionConfirmed()
        {
            connectionTimer.Stop();

            // TODO:
            // set internal value to know we're connected to a serial device
            // but also to know it's actually the ESP32
        }
    }
}
