using DynamiX_HMI.Serial;
using System;
using System.Collections.Generic;
using System.Linq;
using System.Text;
using System.Threading.Tasks;

namespace DynamiX_HMI.Sequencer
{
    public enum StateTransition
    {
        None,
        Disconnected,
        Connecting,
        Connected, // idle
        BottomOut,
        Requesting,
        Calibrating,
        Starting,
        Running,
        Finished,
        Safety,     // the ESP stopped the motor: a fault, or the safety circuit (door, e-stop) opened
    }


    internal class MachineController
    {
        
        private Func<CommandPacket, StateTransition> StateDelegate;
        //private delegate StateTransition StateCommandDelegate(CommandPacket command);
        private StateTransition lastTransition; // should be equivalent to current state


        public MachineController(SerialController controller)
        {

            StateDelegate = DoStateDisconnected;
            lastTransition = StateTransition.Disconnected;

        }

        /// <summary> True before the handshake and after the link is lost or closed. </summary>
        public bool IsDisconnected => StateDelegate == DoStateDisconnected;

        /// <summary> True in Idle: nothing running, a run or a bottom out can be started. </summary>
        public bool IsIdle => StateDelegate == DoStateIdle;

        /// <summary> True while the ESP has the motor stopped for safety: only Rearm (or the reset button) leaves it. </summary>
        public bool IsSafety => StateDelegate == DoStateSafety;

        public StateTransition State => lastTransition;
        public StateTransition GetCurrentState()
        {
            return lastTransition;
        }

        public StateTransition CommandTransition(CommandPacket command)
        {
            //StateDelegate = IdleState;

            if (command.flag == CommandFlags.GUI_disconnected)
            {
                StateDelegate = DoStateDisconnected;
                lastTransition = StateTransition.Disconnected;
                return StateTransition.Disconnected;
            }
            // Everything else is up to the state we are in (the functions below). GUI_check_connection (the Connect
            // button) is only accepted by Disconnected and Connecting: the button does nothing while connected, and
            // a port switch goes through GUI_disconnected first.

            // Change the state handler
            StateTransition transitionType = StateDelegate(command);
            if (transitionType != StateTransition.None)
            {
                lastTransition = transitionType;
            }

            return transitionType;
        }

        private StateTransition DoStateDisconnected(CommandPacket command)
        {
            switch (command.flag)
            {
                case CommandFlags.GUI_check_connection:
                    StateDelegate = DoStateConnecting;
                    return StateTransition.Connecting;
                default:
                    return StateTransition.None;
            }
        }

        private StateTransition DoStateConnecting(CommandPacket command)
        {
            switch (command.flag)
            {
                case CommandFlags.GUI_check_connection:
                    StateDelegate = DoStateConnecting;
                    return StateTransition.Connecting;
                case CommandFlags.ESP_good_connection:
                    StateDelegate = DoStateIdle;
                    return StateTransition.Connected;
                default:
                    return StateTransition.None;
            }
        }

        private StateTransition DoStateIdle(CommandPacket command)
        {
            // BASICALLY, these state functions needs to check the conditions 
            // required to change state. They are triggered when a command is recieved.

            // State could also run 

            switch (command.flag)
            {
                case CommandFlags.GUI_disconnected:
                    StateDelegate = DoStateDisconnected;
                    return StateTransition.Disconnected;
                case CommandFlags.GUI_click_start:
                    StateDelegate = DoStateRequesting;
                    return StateTransition.Requesting;
                case CommandFlags.GUI_bottom_out:
                    StateDelegate = DoStateBottomOut;
                    return StateTransition.BottomOut;
                // The ESP answered a heartbeat with "not connected": it rebooted, or it dropped us after a
                // silence and stopped the motor. Whatever we thought we were doing is over: shake hands again.
                // Every connected state does this.
                // TODO: Check what actually triggers this and if it's better to enter Disconnected instead.
                // If we don't enter Disconnected, some ongoing stuff might end up hanging. Double check this.
                case CommandFlags.ESP_not_connected:
                    StateDelegate = DoStateConnecting;
                    return StateTransition.Connecting;
                // The ESP stopped the motor (e-stop, door, drive fault, or a fault it found itself): Safety from
                // any connected state. The ESP sends it again on each reconnection, so Safety itself ignores it.
                case CommandFlags.ESP_emergency:
                    StateDelegate = DoStateSafety;
                    return StateTransition.Safety;
                default:
                    return StateTransition.None;
            }

        }

        // Bottom out running on the ESP: no run can be started until it ends.
        private StateTransition DoStateBottomOut(CommandPacket command)
        {
            switch (command.flag)
            {
                case CommandFlags.ESP_bottom_out_data:  // done (the stroke it measured)
                    StateDelegate = DoStateIdle;
                    return StateTransition.Connected;
                case CommandFlags.ESP_run_denied:       // bottom out refused
                    StateDelegate = DoStateIdle;
                    return StateTransition.Connected;
                case CommandFlags.GUI_abort:
                    StateDelegate = DoStateIdle;
                    return StateTransition.Connected;
                case CommandFlags.ESP_not_connected:
                    StateDelegate = DoStateConnecting;
                    return StateTransition.Connecting;
                case CommandFlags.ESP_emergency:
                    StateDelegate = DoStateSafety;
                    return StateTransition.Safety;
                default:
                    return StateTransition.None;
            }
        }
        private StateTransition DoStateRequesting(CommandPacket command)
        {
            //if (command.flag == CommandFlags.ESP_run_accepted)
            //{
            //    StateDelegate = DoStateStarting;
            //    return StateTransition.Starting;
            //}
            //return StateTransition.None;

            // Need to check for ESP refusal message
            // those can be caused by the drive not being able to recieve commands

            switch (command.flag)
            {
                case CommandFlags.ESP_run_accepted:
                    StateDelegate = DoStateCalibrating;
                    return StateTransition.Calibrating;
                case CommandFlags.ESP_run_denied:
                    StateDelegate = DoStateIdle;
                    return StateTransition.Connected;
                case CommandFlags.GUI_abort:
                    StateDelegate = DoStateIdle;
                    return StateTransition.Connected;
                case CommandFlags.ESP_not_connected:
                    StateDelegate = DoStateConnecting;
                    return StateTransition.Connecting;
                case CommandFlags.ESP_emergency:
                    StateDelegate = DoStateSafety;
                    return StateTransition.Safety;
                default:
                    return StateTransition.None;
            }
        }
        private StateTransition DoStateCalibrating(CommandPacket command)
        {
            switch (command.flag)
            {
                case CommandFlags.ESP_calibration_data:
                    StateDelegate = DoStateStarting;
                    return StateTransition.Starting;
                case CommandFlags.ESP_run_denied:
                    StateDelegate = DoStateIdle;
                    return StateTransition.Connected;
                case CommandFlags.GUI_abort:
                    StateDelegate = DoStateIdle;
                    return StateTransition.Connected;
                case CommandFlags.ESP_not_connected:
                    StateDelegate = DoStateConnecting;
                    return StateTransition.Connecting;
                case CommandFlags.ESP_emergency:
                    StateDelegate = DoStateSafety;
                    return StateTransition.Safety;
                default:
                    return StateTransition.None;
            }
        }

        private StateTransition DoStateStarting(CommandPacket command)
        {
            switch (command.flag)
            {
                case CommandFlags.ESP_run_starting:
                    StateDelegate = DoStateRunning;
                    return StateTransition.Running;
                case CommandFlags.ESP_run_denied:
                    StateDelegate = DoStateIdle;
                    return StateTransition.Connected;
                case CommandFlags.GUI_abort:
                    StateDelegate = DoStateIdle;
                    return StateTransition.Connected;
                case CommandFlags.ESP_not_connected:
                    StateDelegate = DoStateConnecting;
                    return StateTransition.Connecting;
                case CommandFlags.ESP_emergency:
                    StateDelegate = DoStateSafety;
                    return StateTransition.Safety;
                default:
                    return StateTransition.None;
            }
        }
        private StateTransition DoStateRunning(CommandPacket command)
        {
            switch (command.flag)
            {
                case CommandFlags.ESP_run_finished:
                    StateDelegate = DoStateFinished;
                    return StateTransition.Finished;
                case CommandFlags.GUI_abort:
                    StateDelegate = DoStateIdle;
                    return StateTransition.Connected;
                case CommandFlags.ESP_not_connected:
                    StateDelegate = DoStateConnecting;
                    return StateTransition.Connecting;
                case CommandFlags.ESP_emergency:
                    StateDelegate = DoStateSafety;
                    return StateTransition.Safety;
                default:
                    return StateTransition.None;
            }
        }


        private StateTransition DoStateFinished(CommandPacket command)
        {
            switch (command.flag)
            {
                case CommandFlags.GUI_run_completed:
                    StateDelegate = DoStateIdle;
                    return StateTransition.Connected;
                case CommandFlags.GUI_abort:
                    StateDelegate = DoStateIdle;
                    return StateTransition.Connected;
                case CommandFlags.ESP_not_connected:
                    StateDelegate = DoStateConnecting;
                    return StateTransition.Connecting;
                case CommandFlags.ESP_emergency:
                    StateDelegate = DoStateSafety;
                    return StateTransition.Safety;
                default:
                    return StateTransition.None;
            }
        }

        // Motor stopped by the ESP. Only the ESP leaves Safety: when Rearm (GUI_rearm) worked, or the
        // machine's reset button closed the safety circuit again. It tells us with ESP_emergency_clear.
        // Stop is sent to the ESP but doesn't change the state here.
        private StateTransition DoStateSafety(CommandPacket command)
        {
            switch (command.flag)
            {
                case CommandFlags.ESP_emergency_clear:
                    StateDelegate = DoStateIdle;
                    return StateTransition.Connected;

                case CommandFlags.ESP_not_connected:
                    StateDelegate = DoStateConnecting;
                    return StateTransition.Connecting;
                case CommandFlags.ESP_emergency:
                    return StateTransition.None; // already there
                default:
                    return StateTransition.None;
            }
        }


    }
}
