using DynamiX_HMI.Grapher;
using DynamiX_HMI.Analysis;
using DynamiX_HMI.Config;
using DynamiX_HMI.Menus;
using DynamiX_HMI.Sequencer;
using DynamiX_HMI.Serial;
using System;
using System.Collections.Generic;
using System.ComponentModel;
using System.Data;
using System.Diagnostics.Metrics;
using System.Drawing;
using System.IO.Ports;
using System.Linq;
using System.Reflection;
using System.Reflection.Emit;
using System.Text;
using System.Threading.Tasks;
using System.Windows.Forms;
using static System.Net.Mime.MediaTypeNames;


namespace DynamiX_HMI
{
    public partial class MasterForm : Form
    {
        //private SerialForm serialForm;
        private SerialController serialController;
        private GraphController graphController;
        private MachineController machineController;
        private Logger logger;

        private bool machineConnected; // TODO: move this to machineController like the live graph flag

        // Heartbeat, both ways, from one timer on the UI thread (so a frozen GUI stops pinging):
        //  - GUI -> ESP: GUI_heartbeat every HeartbeatPeriodMs. The ESP stops the motor after 1000 ms of
        //    silence (GUI_TIMEOUT_MS in config.h): five missed pings in a row stop the run.
        //  - ESP -> GUI: the ESP sends live data every 200 ms, in every state. Nothing from it for
        //    EspTimeoutMs and the port is closed and the machine goes to Disconnected.
        private const int HeartbeatPeriodMs = 200;
        private const int EspTimeoutMs = 1000;
        private System.Windows.Forms.Timer heartbeatTimer;

        // What was measured, kept for the next run: the tare (the force with nothing moving, from the live data) and
        // the calibration cycle
        private RunCalibration runCalibration = new RunCalibration();
        // The last stroke measured by the ESP32, by a bottom out or a run's calibration (0 = none yet)
        private double strokeMm;
        // A new stroke further than this fraction from the last one is reported as an error (the run goes on)
        private const double StrokeChangeLimit = 0.10;
        // The last seconds of the force while idle, for the TAR button
        private readonly TareBuffer tareBuffer = new TareBuffer();
        private readonly System.Diagnostics.Stopwatch tareClock = System.Diagnostics.Stopwatch.StartNew();
        private float temperatureData;
        private readonly ToolTip projectTip = new ToolTip();

        public MasterForm()
        {
            // GUI Setup
            InitializeComponent();
            mainSplitContainerLeft.SplitterMoved += (s, e) => ActiveControl = null;
            mainSplitContainerRight.SplitterMoved += (s, e) => ActiveControl = null;

            // Backend setup
            machineConnected = false;

            serialController = new SerialController();
            serialController.SetGuiHandle(HandleSerialData, HandleSerialCommand);
            // a write or a read failed: the cable was pulled. Raised on whatever thread noticed.
            serialController.LinkLost += reason =>
            {
                try { BeginInvoke(() => EspLost(reason)); } catch { }
            };
            serialPanel.BindSerialController(serialController);
            serialPanel.SetGuiHandle(HandleSerialCommand);

            optionPanel1.SetSerialHandle(serialController.SendGuiCommand); // failsafe and reboot go straight to the ESP

            logger = new Logger(buttonConnection, richTextBoxMessages, labelStatus);

            graphController = new GraphController(runPanel1, graphPanel1, logger.SetMessage);

            machineController = new MachineController(serialController);

            // The active project: its folder is where the runs are read from and written to. Loaded again from the
            // settings; no saved folder, or one that is gone: no project, and the machine stays locked.
            textBoxProject.PlaceholderText = "No project selected";
            textBoxProject.SizeChanged += (s, e) => ShowProjectPath();
            string savedProject = AppSettings.Current.ProjectPath;
            if (savedProject.Length > 0)
            {
                if (Directory.Exists(savedProject))
                {
                    OpenProject(savedProject);
                }
                else
                {
                    logger.SetMessage("Project folder not found: " + savedProject + ". No project loaded");
                }
            }
            ShowProjectPath();

            // The options page takes the place of the graphs: the Options button swaps them
            rightGridLayout.Controls.Remove(optionPanel1);
            centerGridLayout.Controls.Add(optionPanel1, 0, 1);
            optionPanel1.Visible = false;
            rightGridLayout.RowStyles[1].Height = 0;
            optionPanel1.SettingsChanged += OnSettingsChanged;

            // auto-resize left and right panels to fit content
            //mainSplitContainerRight.SplitterDistance = Math.Max(200, mainSplitContainerRight.Width - 340); // room for the run list
            //mainSplitContainerLeft.SplitterDistance = Math.Max(mainSplitContainerLeft.Panel1MinSize, 345); // room for the sequence table



            heartbeatTimer = new System.Windows.Forms.Timer();
            heartbeatTimer.Interval = HeartbeatPeriodMs;
            heartbeatTimer.Tick += new EventHandler(HeartbeatTimer_Tick);
            heartbeatTimer.Start(); // always on: it only does something while the machine is connected


        }


        /// <summary>
        /// SerialController must pass through this function to switch threading context
        /// </summary>
        public void HandleSerialData(List<DataPointRaw> points)
        {
            //graphController.AddPoints(points);
            try { this.BeginInvoke(SafeHandleSerialData, points); } catch { }
        }
        /// <summary> Must only be invoked by HandleSerialData() </summary>
        private void SafeHandleSerialData(List<DataPointRaw> points)
        {
            // converted to mm, N and s inside (raw counts if conversion is off in the options)
            graphController.AddRawPoints(points);
        }


        /// <summary>
        /// SerialController must pass through this function to switch threading context
        /// </summary>
        public void HandleSerialCommand(CommandPacket command)
        {
            try { this.BeginInvoke(SafeHandleSerialCommand, command); } catch { }

        }
        /// <summary> Must only be invoked by HandleSerialCommand() </summary>
        private void SafeHandleSerialCommand(CommandPacket command)
        {

            switch (command.flag)
            {
                // RETURN cases 

                case CommandFlags.ESP_live_data:
                    SetLiveData(command);
                    return;

                case CommandFlags.GUI_force_reboot:
                    logger.SetMessage("Rebooting ESP32");
                    serialController.SendGuiCommand(command); // CommandFlags.GUI_force_reboot
                    // TODO would we want to passthrough and enter disconnected state?
                    // If we stay in idle, HMI could in theory request stuff and never get an answer
                    return;

                // BREAK cases

                case CommandFlags.GUI_abort:
                    logger.SetMessage("Run Aborted");
                    serialController.SendGuiCommand(command); // CommandFlags.GUI_abort
                    break;

                case CommandFlags.ESP_good_connection:
                    optionPanel1.SendFailsafe();
                    break;

                case CommandFlags.ESP_not_connected:
                    // the state machine below sends the GUI back to Connecting (new handshake)
                    logger.SetMessage("ESP32 dropped the link (restarted, or it lost the GUI): reconnecting");
                    break;

                case CommandFlags.ESP_bottom_out_data:
                    SetBottomOutData(command);
                    break;

                case CommandFlags.ESP_calibration_data:
                    SetCalibrationData(command);
                    break;

                case CommandFlags.ESP_sequence_separator:
                    if (!graphController.TryAddSequenceSeparator(command, temperatureData))
                    {
                        logger.SetMessage("ERROR: bad sequence separator (" + command.payload.Length + " bytes)");
                    }
                    break;

                default:
                    if (command.payload.Length > 0)
                    {
                        logger.SetMessage(command);
                    }
                    break;
            }


            switch (machineController.CommandTransition(command))
            {
                case StateTransition.Disconnected:
                    EnterStateDisconnected();
                    break;
                case StateTransition.Connecting:
                    EnterStateConnecting();
                    break;
                case StateTransition.Connected:
                    EnterStateConnected();
                    break;
                case StateTransition.BottomOut:
                    EnterStateBottomOut();
                    break;
                case StateTransition.Safety:
                    EnterStateSafety();
                    break;
                case StateTransition.Requesting:
                    EnterStateRequesting();
                    break;
                case StateTransition.Calibrating:
                    EnterStateCalibrating();
                    break;
                case StateTransition.Starting:
                    EnterStateStarting();
                    break;
                case StateTransition.Running:
                    EnterStateRunning();
                    break;
                case StateTransition.Finished:
                    EnterStateFinished();
                    break;
                case StateTransition.None:  // do nothing
                default:                    // do nothing
                    break;
            }
        }


        // --------------------------------------------------------
        // Button Clicks
        // --------------------------------------------------------

        private void ButtonConnection_Click(object sender, EventArgs e)
        {
            if (serialPanel.Visible)
            {
                serialPanel.HidePanel();
            }
            else
            {
                serialPanel.OpenPanel();
            }
        }

        private void buttonOptions_Click(object sender, EventArgs e)
        {
            // the options page and the graphs share the same place
            bool showOptions = !optionPanel1.Visible;
            optionPanel1.Visible = showOptions;
            graphPanel1.Visible = !showOptions;
            if (showOptions)
            {
                optionPanel1.BringToFront();
            }
            buttonOptions.Text = showOptions ? "Graphs" : "Options";
        }

        /// <summary> A setting changed on the options page (already saved): analysis, graphs and units follow. </summary>
        private void OnSettingsChanged()
        {
            graphController.SettingsChanged();
        }

        // --------------------------------------------------------
        // Project
        // --------------------------------------------------------

        /// <summary> The machine can't measure anything until a project says where the runs go. </summary>
        private bool RequireProject()
        {
            if (graphController.HasProject)
            {
                return true;
            }
            logger.SetMessage("DENIED: no project selected (New Project or Load Project)");
            return false;
        }

        /// <summary> New Project: pick a place and make the project's folder there (the dialog has Make New Folder). </summary>
        private void buttonProjectNew_Click(object? sender, EventArgs e)
        {
            using var dialog = new FolderBrowserDialog
            {
                Description = "Select the place for the new project, then press Make New Folder, name it and select it. "
                              + "The folder's name is the project's name.",
                UseDescriptionForTitle = true,
                ShowNewFolderButton = true,
                InitialDirectory = Directory.Exists(AppSettings.Current.DataFolder) ? AppSettings.Current.DataFolder : "",
            };
            if (dialog.ShowDialog(this) == DialogResult.OK)
            {
                ChangeProject(dialog.SelectedPath);
            }
        }

        /// <summary> Load Project and [...]: pick the folder of an existing project. </summary>
        private void buttonProjectLoad_Click(object? sender, EventArgs e)
        {
            string current = graphController.ProjectFolder;
            using var dialog = new FolderBrowserDialog
            {
                Description = "Select the project's folder",
                UseDescriptionForTitle = true,
                ShowNewFolderButton = false,
                InitialDirectory = Directory.Exists(current) ? Path.GetDirectoryName(current) ?? "" : "",
            };
            if (dialog.ShowDialog(this) == DialogResult.OK)
            {
                ChangeProject(dialog.SelectedPath);
            }
        }

        /// <summary> The user chose another project: not while the machine is busy, and not if that loses a run. </summary>
        private void ChangeProject(string folder)
        {
            if (machineConnected && !machineController.IsIdle)
            {
                logger.SetMessage("DENIED: stop the machine before changing the project");
                return;
            }
            if (graphController.HasUnsavedRuns
                && MessageBox.Show(this, "Some runs of the list were never saved (saving runs automatically is off). "
                                         + "Changing the project loses them.\n\nChange the project anyway?",
                                   "Change project", MessageBoxButtons.YesNo, MessageBoxIcon.Warning) != DialogResult.Yes)
            {
                return;
            }
            OpenProject(folder);
        }

        /// <summary> Loads the project's runs, remembers its folder in the settings and shows it. </summary>
        private void OpenProject(string folder)
        {
            if (graphController.LoadProject(folder))
            {
                AppSettings.Current.ProjectPath = folder;
                try
                {
                    AppSettings.Current.Save(AppSettings.DefaultPath);
                }
                catch (Exception ex)
                {
                    logger.SetMessage("Could not save the settings: " + ex.Message);
                }
            }
            ShowProjectPath();
        }

        /// <summary> The project's path in the text box; too long for it: the start is cut, so the last folder shows. </summary>
        private void ShowProjectPath()
        {
            string path = graphController.ProjectFolder;
            projectTip.SetToolTip(textBoxProject, path.Length > 0 ? path : "No project selected");
            int available = textBoxProject.ClientSize.Width - 8;
            string shown = path;
            if (available > 0 && TextRenderer.MeasureText(path, textBoxProject.Font).Width > available)
            {
                int start = 1;
                while (start < path.Length - 1 && TextRenderer.MeasureText("..." + path.Substring(start), textBoxProject.Font).Width > available)
                {
                    start++;
                }
                shown = "..." + path.Substring(start);
            }
            textBoxProject.Text = shown;
        }

        /// <summary>
        /// Rearm: the operator's own reset button. The ESP resets the drive's fault and, if the safety circuit
        /// is closed (door shut, e-stop released), leaves the safety stop and answers ESP_emergency_clear, which
        /// brings the machine back to Idle. If the circuit can't be closed it says so, and the machine stays stopped.
        /// </summary>
        private void buttonRearm_Click(object sender, EventArgs e)
        {
            if (!machineConnected)
            {
                logger.SetMessage("DENIED: Machine not connected");
                return;
            }
            if (!machineController.IsSafety)
            {
                logger.SetMessage("Rearm: nothing to clear, the machine is not stopped for safety");
                return;
            }
            logger.SetMessage("Rearm: asking the machine to reset the drive and the safety circuit");
            serialController.SendGuiCommand(new CommandPacket(CommandFlags.GUI_rearm));
        }

        /// <summary>
        /// TAR: the force now, with whatever is on the load cell (a mounting fixture included), is the zero of the
        /// next runs. It is the average of the last TareBuffer.WindowS seconds of the live data, so it is instant.
        /// </summary>
        private void buttonTar_Click(object sender, EventArgs e)
        {
            if (!machineConnected)
            {
                logger.SetMessage("DENIED: Machine not connected");
                return;
            }
            if (!machineController.IsIdle)
            {
                logger.SetMessage("DENIED: TAR only from Idle");
                return;
            }
            if (!tareBuffer.TryGet(out double mean, out double sigma, out int count, out double spanS))
            {
                logger.SetMessage("DENIED: TAR needs " + TareBuffer.MinSpanS.ToString("0.#") + " s of readings with the machine idle ("
                                  + spanS.ToString("0.0") + " s so far)");
                return;
            }
            AppSettings set = AppSettings.Current;
            runCalibration.EmptyForceN = set.ForceN(mean);
            double sigmaN = Math.Abs(set.ForceN(mean + sigma) - set.ForceN(mean));
            logger.SetMessage("TAR: " + runCalibration.EmptyForceN.ToString("0.##") + " N (average of the last "
                              + spanS.ToString("0.0") + " s, " + count + " readings, \u00B1" + sigmaN.ToString("0.##") + " N)");
        }

        /// <summary> Bottom out: the ESP finds the stroke and parks the yoke at the bottom. </summary>
        private void buttonBottomOut_Click(object sender, EventArgs e)
        {
            if (!machineConnected)
            {
                logger.SetMessage("DENIED: Machine not connected");
                return;
            }
            if (!machineController.IsIdle)
            {
                logger.SetMessage("DENIED: bottom out only from Idle");
                return;
            }
            if (!RequireProject())
            {
                return;
            }
            HandleSerialCommand(new CommandPacket(CommandFlags.GUI_bottom_out, "")); // Idle -> BottomOut
        }

        private void buttonMachineStart_Click(object sender, EventArgs e)
        {
            if (!machineConnected)
            {
                logger.SetMessage("DENIED: Machine not connected");
                return;
            }
            if (!RequireProject())
            {
                return;
            }
            HandleSerialCommand(new CommandPacket(CommandFlags.GUI_click_start, ""));
            //machineController.StartMachine();
            //serialController.startcommunication...
            //serialController.HandleGuiCommand(0, "1\n");
        }

        private void buttonMachineStop_Click(object sender, EventArgs e)
        {
            HandleSerialCommand(new CommandPacket(CommandFlags.GUI_abort, ""));
            //machineController.StopMachine();
            //serialController.HandleGuiCommand(0, "0\n");
        }

        // --------------------------------------------------------
        // State transitions
        // --------------------------------------------------------

        /// <summary>
        /// The link dropped during a run: keep the points received so far, if any, as the run's result.
        /// </summary>
        private void FinishRunIfInProgress()
        {
            if (graphController.RunInProgress)
            {
                graphController.FinishRun();
            }
        }

        // 
        // State transition handlers
        //
        private void EnterStateDisconnected()
        {
            // Condition: Any
            // Trigger:
            // Actions:
            // Transition:

            machineConnected = false;

            FinishRunIfInProgress();

            buttonConnection.Text = "Not Connected";
            logger.SetState("Disconnected");

            groupBoxMachine.Text = "Machine Control: Not Connected";
            buttonRearm.Enabled = false;
            buttonTar.Enabled = false;
            buttonBottomOut.Enabled = false;
            buttonMachineStart.Enabled = false;
        }

        // 
        // State transition handlers
        //
        private void EnterStateConnecting()
        {
            // Condition: Any
            // Trigger:
            // Actions:
            // Transition:

            machineConnected = false;

            FinishRunIfInProgress(); // the ESP lost the link in the middle of a run

            buttonConnection.Text = "Connecting...";
            logger.SetState("Connecting");
            serialPanel.StartConnectionTimeout(); // no answer in 2 s: the panel closes the port
            // TODO
            serialController.SendGuiCommand(new CommandPacket(CommandFlags.GUI_check_connection));
        }
        private void EnterStateConnected()
        {
            // Condition: Disconnected
            // Trigger: <connection_acknowledge> recieved from ESP32
            // Actions: Display updated connection message
            // Transition: Idle state
            serialPanel.ConnectionConfirmed(); // stop timeout timer
            machineConnected = true;

            buttonConnection.Text = "Connected: Shock Dyno";
            logger.SetState("Idle");
            groupBoxMachine.Text = "Machine Control: Armed";
            buttonRearm.Enabled = false;
            buttonTar.Enabled = true;
            buttonBottomOut.Enabled = true;
            buttonMachineStart.Enabled = true;

            serialController.SendGuiCommand(new CommandPacket(CommandFlags.GUI_abort)); // TODO: doublecheck
            // a lot of functions trigger the GUI_abort to return to idle
            // which already sends a abort flag
            // maybe remove the one here to avoid double abort message
            // also: to send an abort on first connection, check for a ESP_good_connection instead

            
        }
        private void EnterStateBottomOut()
        {
            // Condition: Idle
            // Trigger: [Bottom out] button
            // Actions: send the bottom out request to the ESP
            // Transition: Idle on <ESP_bottom_out_data> (done), <ESP_run_denied> (refused) or Stop
            logger.SetState("Bottom out");
            serialController.SendGuiCommand(new CommandPacket(CommandFlags.GUI_bottom_out));
        }

        private void EnterStateSafety()
        {
            // Condition: any connected state
            // Trigger: <ESP_emergency> (the ESP has already stopped the motor)
            // Actions: tell the user how to get out (the heartbeat goes on: the ESP still needs it), enable Rearm
            // Transition: Idle on <ESP_emergency_clear> (Rearm worked, or the machine's reset button was pressed)
            logger.SetState("Safety");
            logger.SetMessage("Safety active: the motor is stopped. Deal with the cause (door, e-stop), then press Rearm");


            groupBoxMachine.Text = "Machine Control: Safety Active";
            buttonRearm.Enabled = true;
            buttonTar.Enabled = false;
            buttonBottomOut.Enabled = false;
            buttonMachineStart.Enabled = false;
        }

        private void EnterStateRequesting()
        {
            // Condition: Connected
            // Trigger: [Start] button has been clicked
            // Actions: Check wave formats, send run request to ESP
            // Transition: Requesting state
            logger.SetState("Requesting");

            // ---------- Validating Run Configuration
            // Validate Callibration 

            // TODO


            // Validating sequence
            // (a row in mm/s needs the stroke, which the calibration of this run measures: its limits are
            // checked after it, when the sequence is sent)
            int stepCount = 0;
            if (sequencePanel1.CheckSequence(out stepCount))
            {
                // Good sequence
                logger.SetMessage("Good configuration sequence");
            }
            else
            {
                logger.SetMessage("ERROR: " + sequencePanel1.ErrorText + ". Run not requested");
                HandleSerialCommand(new CommandPacket(CommandFlags.GUI_abort, "")); // back to Idle
                return;
            }


            // ---------- Validating Run Configuration --- end

            // The payload is the number of GUI_send_sequence steps that will follow, so the ESP
            // can ready its queue and check at the start that every step arrived.
            // (the encoder sends each char as one byte)
            serialController.SendGuiCommand(new CommandPacket(CommandFlags.GUI_run_request, ((char)stepCount).ToString()));
        }

        private void EnterStateCalibrating()
        {
            logger.SetState("Calibrating");

            // The force failsafe is no longer part of it: OptionPanel sends it (GUI_set_failsafe)
            // on each connection and whenever it changes.
            serialController.SendGuiCommand(new CommandPacket(CommandFlags.GUI_calibrate));

        }


        private void EnterStateStarting()
        {
            // Condition: Requested
            // Trigger: <ESP_run_accepted>
            // Actions: set up point reception buffer, set graph to live mode, send wave, send start
            // Transition: AwaitingStart state
            logger.SetState("Starting");

            // The speeds are worked out with the stroke the calibration just measured (SetCalibrationData). A step
            // that can't be run with it (too fast for the drive, ...) stops the run here, before anything moves.
            if (!sequencePanel1.MakeSequence(out List<CommandPacket> sequence)
                || !sequencePanel1.GetPlan(out List<(double targetMmS, double hz, int cycles)> plan))
            {
                logger.SetMessage("ERROR: " + sequencePanel1.ErrorText + ". Run not started");
                HandleSerialCommand(new CommandPacket(CommandFlags.GUI_abort, "")); // drops the run on the ESP, back to Idle
                return;
            }

            // A new run in the run list: the plan is what is sent to the ESP, the calibration what it just measured
            graphController.BeginRun(plan, runCalibration.Clone(), temperatureData, sequencePanel1.RunName);

            // Send every step of the sequence (CommandFlags.GUI_send_sequence), then the start command.

            foreach (CommandPacket packet in sequence)
            {
                serialController.SendGuiCommand(packet);
            }

            serialController.SendGuiCommand(new CommandPacket(CommandFlags.GUI_run_start, ""));


        }
        private void EnterStateRunning()
        {
            // Condition: AwaitingStart
            // Trigger: <start_permition> recieved from ESP32
            // Actions: Set graphs to live view mode
            // Transition: Running state
            logger.SetState("Running");
        }
        private void EnterStateFinished()
        {
            // Condition: Running 
            // Trigger: <run_finished> sent from ESP
            // Actions: Process the run data 
            // Transition: Idle State
            logger.SetState("Finished");

            graphController.FinishRun();

            HandleSerialCommand(new CommandPacket(CommandFlags.GUI_run_completed, "Run finished, graph ready"));

        }

        // --------------------------------------------------------
        // Heartbeat
        // --------------------------------------------------------

        private void HeartbeatTimer_Tick(object? sender, EventArgs e)
        {
            // Only once the ESP answered the handshake. Before that the connection panel's own
            // timeout decides, and the ESP may still be starting up.
            if (!machineConnected)
            {
                return;
            }

            // A port that isn't open any more is as lost as a silent one (it must not end the watchdog: nothing
            // else would ever leave Connected).
            if (!serialController.IsConnected())
            {
                EspLost("Serial port closed: disconnected");
                return;
            }
            if (serialController.SilenceMs > EspTimeoutMs)
            {
                EspLost("ESP32 stopped responding: disconnected");
                return;
            }

            serialController.SendGuiCommand(new CommandPacket(CommandFlags.GUI_heartbeat));
        }

        /// <summary>
        /// Nothing came from the ESP for EspTimeoutMs (crashed, restarting), or the port itself failed
        /// (unplugged): close the port and send the machine to Disconnected. The drive has its own timeout
        /// to stop the motor.
        /// </summary>
        private void EspLost(string message)
        {
            if (machineController.IsDisconnected)
            {
                return; // the timer and the port's own error can both get here: the first one counts
            }
            serialController.DropDeadPort(); // never waits: a port whose device is gone can hang Close
            serialPanel.ConnectionLost(message);
            SafeHandleSerialCommand(new CommandPacket(CommandFlags.GUI_disconnected, message));
        }

        // --------------------------------------------------------
        // 
        // --------------------------------------------------------

        private int DecodePayloadInt(string payload, int startByte)
        {
            // Convert 3 chars from the payload to int using the usual 24 bits encoding
            // (big-endian, two's complement). The decoder stores each wire byte as one char
            // (0-255), so the chars are the bytes. The caller checks the payload length.
            int u = ((payload[startByte] & 0xFF) << 16)
                  | ((payload[startByte + 1] & 0xFF) << 8)
                  | (payload[startByte + 2] & 0xFF);
            return (u ^ 0x800000) - 0x800000; // sign-extend from bit 23
        }

        /// <summary>
        /// ESP_live_data, sent by the ESP every 200 ms: position, pos min, pos max, force, temperature.
        /// Each value is 24-bit two's complement, big-endian: raw counts (like the data points),
        /// except the temperature, in 0.01 degC.
        /// Min/max come from the latest bottom out or calibration (0 if neither was done), the stroke is
        /// computed here. The ESP sends 0 for any value it doesn't have.
        /// </summary>
        private void SetLiveData(CommandPacket command)
        {
            if (command.payload.Length < 15)
            {
                logger.SetMessage("ERROR: bad live data (" + command.payload.Length + " bytes)");
                return;
            }
            int position = DecodePayloadInt(command.payload, 0);
            int posMin = DecodePayloadInt(command.payload, 3);
            int posMax = DecodePayloadInt(command.payload, 6);
            int force = DecodePayloadInt(command.payload, 9);
            int temperature = DecodePayloadInt(command.payload, 12);

            // mm and N (raw counts if conversion is off in the options)
            AppSettings set = AppSettings.Current;
            labelPosVal.Text = set.PositionMm(position).ToString("0.##");
            labelForceVal.Text = set.ForceN(force).ToString("0.##");
            optionPanel1.SetLiveRaw(position, force);
            graphController.AddLiveData(position, force);
            // Only an idle machine gives a still load cell. 0 and 0 is the ESP's "no sensor values".
            if (machineConnected && machineController.IsIdle && (position != 0 || force != 0))
            {
                tareBuffer.Add(tareClock.Elapsed.TotalSeconds, force);
            }
            else
            {
                tareBuffer.Clear();
            }
            if (posMin == 0 && posMax == 0)
            {
                // no bottom out or calibration yet: converting 0 counts would show a made-up position
                labelPosMinVal.Text = "-";
                labelPosMaxVal.Text = "-";
                labelStrokeVal.Text = "-";
                sequencePanel1.UpdateStroke(0, false);
            }
            else
            {
                float min = (float)set.PositionMm(posMin);
                float max = (float)set.PositionMm(posMax);
                labelPosMinVal.Text = min.ToString("0.##");
                labelPosMaxVal.Text = max.ToString("0.##");
                labelStrokeVal.Text = Math.Abs(max - min).ToString("0.##");
            }
            // The ESP sends hundredths of a degree C (0 = no valid reading for 1 s)
            temperatureData = temperature / 100f;
            labelTempVal.Text = temperatureData.ToString("0.##");

        }

        private void SetBottomOutData(CommandPacket command)
        {
            // ESP_bottom_out_data payload: [pos min][pos max], 24-bit raw counts (6 bytes)
            if (command.payload.Length < 6)
            {
                logger.SetMessage("ERROR: bad bottom out data (" + command.payload.Length + " bytes)");
                return;
            }

            AppSettings set = AppSettings.Current;
            double mmA = set.PositionMm(DecodePayloadInt(command.payload, 0));
            double mmB = set.PositionMm(DecodePayloadInt(command.payload, 3));
            StrokeMeasured(Math.Abs(mmB - mmA), "bottom out"); // abs: a negative scale swaps the ends
        }

        /// <summary>
        /// The ESP32 measured the stroke (a bottom out or a run's calibration). It becomes THE stroke: the speeds of
        /// the next sequence are worked out with it. Further than StrokeChangeLimit from the last one is an error in
        /// the log (the shock or the machine changed), and everything goes on.
        /// </summary>
        private void StrokeMeasured(double newStrokeMm, string source)
        {
            double previous = strokeMm;
            strokeMm = newStrokeMm;
            sequencePanel1.UpdateStroke((float)newStrokeMm, true);

            string was = previous > 0 ? ", was " + previous.ToString("0.##") + " mm" : "";
            logger.SetMessage("Stroke: " + newStrokeMm.ToString("0.##") + " mm (" + source + was + ")", LogLevel.Debug);
            if (previous > 0 && Math.Abs(newStrokeMm - previous) > StrokeChangeLimit * previous)
            {
                logger.SetMessage("Stroke changed to " + newStrokeMm.ToString("0.##") + " mm", LogLevel.Error);
            }
        }

        private void SetCalibrationData(CommandPacket command)
        {
            // ESP_calibration_data payload: [pos min][pos max][bottom force][top force],
            // 24-bit raw counts (12 bytes)
            if (command.payload.Length < 12)
            {
                logger.SetMessage("ERROR: bad calibration data (" + command.payload.Length + " bytes)");
                return;
            }

            AppSettings set = AppSettings.Current;
            int rawMin = DecodePayloadInt(command.payload, 0);
            int rawMax = DecodePayloadInt(command.payload, 3);
            int rawBottom = set.BottomAtHighPosition ? rawMax : rawMin; // which end of the sensor range is the bottom
            int rawTop = set.BottomAtHighPosition ? rawMin : rawMax;
            runCalibration.BottomMm = set.PositionMm(rawBottom);
            runCalibration.TopMm = set.PositionMm(rawTop);
            runCalibration.BottomForceN = set.ForceN(DecodePayloadInt(command.payload, 6));
            runCalibration.TopForceN = set.ForceN(DecodePayloadInt(command.payload, 9));

            // display calibration data
            labelForceMinVal.Text = runCalibration.BottomForceN.ToString("0.##");
            labelForceMaxVal.Text = runCalibration.TopForceN.ToString("0.##");

            // the calibration measured the stroke: it replaces the last one, and this run uses it
            if (runCalibration.Known)
            {
                StrokeMeasured(runCalibration.StrokeMm, "calibration");
            }
        }

        private void checkBoxError_CheckedChanged(object sender, EventArgs e)
        {
            bool isChecked = ((CheckBox)sender).Checked;
            logger.ToggleVilisbity(LogLevel.Error, isChecked);
        }

        private void checkBoxMessage_CheckedChanged(object sender, EventArgs e)
        {
            bool isChecked = ((CheckBox)sender).Checked;
            logger.ToggleVilisbity(LogLevel.Normal, isChecked);
        }

        private void checkBoxDebug_CheckedChanged(object sender, EventArgs e)
        {
            bool isChecked = ((CheckBox)sender).Checked;
            logger.ToggleVilisbity(LogLevel.Debug, isChecked);
        }


        [System.Runtime.InteropServices.DllImport("user32.dll")]
        private static extern IntPtr SendMessage(IntPtr hWnd, int msg, IntPtr wParam, IntPtr lParam);

        [System.Runtime.InteropServices.DllImport("user32.dll")]
        private static extern IntPtr GetDesktopWindow();

        /// <summary> Starts the Windows screensaver (WM_SYSCOMMAND, SC_SCREENSAVE). Does nothing if none is set. </summary>
        private void buttonSleep_Click(object? sender, EventArgs e)
        {
            SendMessage(GetDesktopWindow(), 0x0112, (IntPtr)0xF140, IntPtr.Zero);
        }

    }
}
