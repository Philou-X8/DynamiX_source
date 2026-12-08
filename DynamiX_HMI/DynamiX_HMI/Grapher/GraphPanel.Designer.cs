#nullable disable
namespace DynamiX_HMI.Grapher
{
    partial class GraphPanel
    {
        /// <summary>
        /// Required designer variable.
        /// </summary>
        private System.ComponentModel.IContainer components = null;

        /// <summary>
        /// Clean up any resources being used.
        /// </summary>
        /// <param name="disposing">true if managed resources should be disposed; otherwise, false.</param>
        protected override void Dispose(bool disposing)
        {
            if (disposing && (components != null))
            {
                components.Dispose();
            }
            base.Dispose(disposing);
        }

        #region Component Designer generated code

        /// <summary>
        /// Required method for Designer support - do not modify
        /// the contents of this method with the code editor.
        /// </summary>
        private void InitializeComponent()
        {
            components = new System.ComponentModel.Container();
            tabs = new TabControl();
            pageLive = new TabPage();
            tableLayoutLive = new TableLayoutPanel();
            labelStats = new Label();
            plotLiveF = new PlotControl();
            plotLiveX = new PlotControl();
            pageForcePos = new TabPage();
            tableLayoutFx = new TableLayoutPanel();
            panelTogglesFx = new FlowLayoutPanel();
            checkBoxAbsoluteSpeedFx = new CheckBox();
            checkBoxRemoveStaticFx = new CheckBox();
            plotFx = new PlotControl();
            pageForceSpeed = new TabPage();
            tableLayoutFv = new TableLayoutPanel();
            panelTogglesFv = new FlowLayoutPanel();
            checkBoxAbsoluteSpeedFv = new CheckBox();
            checkBoxRemoveStaticFv = new CheckBox();
            plotFv = new PlotControl();
            pagePeak = new TabPage();
            tableLayoutPk = new TableLayoutPanel();
            panelTogglesPk = new FlowLayoutPanel();
            checkBoxAbsoluteSpeedPk = new CheckBox();
            checkBoxRemoveStaticPk = new CheckBox();
            plotPeak = new PlotControl();
            pageTime = new TabPage();
            tableLayoutTime = new TableLayoutPanel();
            plotTimeF = new PlotControl();
            plotTimeX = new PlotControl();
            plotTimeV = new PlotControl();
            liveTimer = new System.Windows.Forms.Timer(components);
            toolTip = new ToolTip(components);
            tabs.SuspendLayout();
            pageLive.SuspendLayout();
            tableLayoutLive.SuspendLayout();
            pageForcePos.SuspendLayout();
            tableLayoutFx.SuspendLayout();
            panelTogglesFx.SuspendLayout();
            pageForceSpeed.SuspendLayout();
            tableLayoutFv.SuspendLayout();
            panelTogglesFv.SuspendLayout();
            pagePeak.SuspendLayout();
            tableLayoutPk.SuspendLayout();
            panelTogglesPk.SuspendLayout();
            pageTime.SuspendLayout();
            tableLayoutTime.SuspendLayout();
            SuspendLayout();
            // 
            // tabs
            // 
            tabs.Controls.Add(pageLive);
            tabs.Controls.Add(pageForcePos);
            tabs.Controls.Add(pageForceSpeed);
            tabs.Controls.Add(pagePeak);
            tabs.Controls.Add(pageTime);
            tabs.Dock = DockStyle.Fill;
            tabs.Location = new Point(0, 0);
            tabs.Name = "tabs";
            tabs.SelectedIndex = 0;
            tabs.ShowToolTips = true;
            tabs.Size = new Size(600, 450);
            tabs.TabIndex = 0;
            // 
            // pageLive
            // 
            pageLive.Controls.Add(tableLayoutLive);
            pageLive.Location = new Point(4, 24);
            pageLive.Name = "pageLive";
            pageLive.Size = new Size(592, 396);
            pageLive.TabIndex = 0;
            pageLive.Text = "Live";
            pageLive.ToolTipText = "Force and position over the last 10 seconds";
            pageLive.UseVisualStyleBackColor = true;
            // 
            // tableLayoutLive
            // 
            tableLayoutLive.ColumnCount = 1;
            tableLayoutLive.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 100F));
            tableLayoutLive.Controls.Add(labelStats, 0, 0);
            tableLayoutLive.Controls.Add(plotLiveF, 0, 1);
            tableLayoutLive.Controls.Add(plotLiveX, 0, 2);
            tableLayoutLive.Dock = DockStyle.Fill;
            tableLayoutLive.Location = new Point(0, 0);
            tableLayoutLive.Margin = new Padding(0);
            tableLayoutLive.Name = "tableLayoutLive";
            tableLayoutLive.RowCount = 3;
            tableLayoutLive.RowStyles.Add(new RowStyle(SizeType.Absolute, 26F));
            tableLayoutLive.RowStyles.Add(new RowStyle(SizeType.Percent, 50F));
            tableLayoutLive.RowStyles.Add(new RowStyle(SizeType.Percent, 50F));
            tableLayoutLive.Size = new Size(592, 396);
            tableLayoutLive.TabIndex = 0;
            // 
            // labelStats
            // 
            labelStats.Dock = DockStyle.Fill;
            labelStats.Location = new Point(0, 0);
            labelStats.Margin = new Padding(0);
            labelStats.Name = "labelStats";
            labelStats.Padding = new Padding(6, 0, 0, 0);
            labelStats.Size = new Size(592, 26);
            labelStats.TabIndex = 0;
            labelStats.Text = "Waiting for data...";
            labelStats.TextAlign = ContentAlignment.MiddleLeft;
            // 
            // plotLiveF
            // 
            plotLiveF.BackColor = Color.White;
            plotLiveF.Dock = DockStyle.Fill;
            plotLiveF.Location = new Point(3, 29);
            plotLiveF.Name = "plotLiveF";
            plotLiveF.Size = new Size(586, 179);
            plotLiveF.TabIndex = 1;
            // 
            // plotLiveX
            // 
            plotLiveX.BackColor = Color.White;
            plotLiveX.Dock = DockStyle.Fill;
            plotLiveX.Location = new Point(3, 214);
            plotLiveX.Name = "plotLiveX";
            plotLiveX.Size = new Size(586, 179);
            plotLiveX.TabIndex = 2;
            // 
            // pageForcePos
            // 
            pageForcePos.Controls.Add(tableLayoutFx);
            pageForcePos.Location = new Point(4, 24);
            pageForcePos.Name = "pageForcePos";
            pageForcePos.Size = new Size(592, 396);
            pageForcePos.TabIndex = 1;
            pageForcePos.Text = "Force/Pos";
            pageForcePos.ToolTipText = "Force over position for the shown runs";
            pageForcePos.UseVisualStyleBackColor = true;
            // 
            // tableLayoutFx
            // 
            tableLayoutFx.ColumnCount = 1;
            tableLayoutFx.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 100F));
            tableLayoutFx.Controls.Add(panelTogglesFx, 0, 0);
            tableLayoutFx.Controls.Add(plotFx, 0, 1);
            tableLayoutFx.Dock = DockStyle.Fill;
            tableLayoutFx.Location = new Point(0, 0);
            tableLayoutFx.Margin = new Padding(0);
            tableLayoutFx.Name = "tableLayoutFx";
            tableLayoutFx.RowCount = 2;
            tableLayoutFx.RowStyles.Add(new RowStyle(SizeType.Absolute, 26F));
            tableLayoutFx.RowStyles.Add(new RowStyle(SizeType.Percent, 100F));
            tableLayoutFx.Size = new Size(592, 396);
            tableLayoutFx.TabIndex = 0;
            // 
            // panelTogglesFx
            // 
            panelTogglesFx.Controls.Add(checkBoxAbsoluteSpeedFx);
            panelTogglesFx.Controls.Add(checkBoxRemoveStaticFx);
            panelTogglesFx.Dock = DockStyle.Fill;
            panelTogglesFx.Location = new Point(0, 0);
            panelTogglesFx.Margin = new Padding(0);
            panelTogglesFx.Name = "panelTogglesFx";
            panelTogglesFx.Size = new Size(592, 26);
            panelTogglesFx.TabIndex = 0;
            panelTogglesFx.WrapContents = false;
            // 
            // checkBoxAbsoluteSpeedFx
            // 
            checkBoxAbsoluteSpeedFx.AutoSize = true;
            checkBoxAbsoluteSpeedFx.Location = new Point(6, 4);
            checkBoxAbsoluteSpeedFx.Margin = new Padding(6, 4, 3, 0);
            checkBoxAbsoluteSpeedFx.Name = "checkBoxAbsoluteSpeedFx";
            checkBoxAbsoluteSpeedFx.Size = new Size(107, 19);
            checkBoxAbsoluteSpeedFx.TabIndex = 0;
            checkBoxAbsoluteSpeedFx.Text = "Absolute speed";
            toolTip.SetToolTip(checkBoxAbsoluteSpeedFx, "Show compression and rebound at positive speed");
            checkBoxAbsoluteSpeedFx.UseVisualStyleBackColor = true;
            checkBoxAbsoluteSpeedFx.CheckedChanged += checkBoxAbsoluteSpeed_CheckedChanged;
            // 
            // checkBoxRemoveStaticFx
            // 
            checkBoxRemoveStaticFx.AutoSize = true;
            checkBoxRemoveStaticFx.Location = new Point(128, 4);
            checkBoxRemoveStaticFx.Margin = new Padding(12, 4, 3, 0);
            checkBoxRemoveStaticFx.Name = "checkBoxRemoveStaticFx";
            checkBoxRemoveStaticFx.Size = new Size(130, 19);
            checkBoxRemoveStaticFx.TabIndex = 1;
            checkBoxRemoveStaticFx.Text = "Remove static force";
            toolTip.SetToolTip(checkBoxRemoveStaticFx, "Show the damping force only, without the preload and the gas spring");
            checkBoxRemoveStaticFx.UseVisualStyleBackColor = true;
            checkBoxRemoveStaticFx.CheckedChanged += checkBoxRemoveStatic_CheckedChanged;
            // 
            // plotFx
            // 
            plotFx.BackColor = Color.White;
            plotFx.Dock = DockStyle.Fill;
            plotFx.Location = new Point(0, 26);
            plotFx.Name = "plotFx";
            plotFx.Size = new Size(592, 370);
            plotFx.TabIndex = 1;
            // 
            // pageForceSpeed
            // 
            pageForceSpeed.Controls.Add(tableLayoutFv);
            pageForceSpeed.Location = new Point(4, 24);
            pageForceSpeed.Name = "pageForceSpeed";
            pageForceSpeed.Size = new Size(592, 396);
            pageForceSpeed.TabIndex = 2;
            pageForceSpeed.Text = "Force/Speed";
            pageForceSpeed.ToolTipText = "Force over speed for the shown runs";
            pageForceSpeed.UseVisualStyleBackColor = true;
            // 
            // tableLayoutFv
            // 
            tableLayoutFv.ColumnCount = 1;
            tableLayoutFv.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 100F));
            tableLayoutFv.Controls.Add(panelTogglesFv, 0, 0);
            tableLayoutFv.Controls.Add(plotFv, 0, 1);
            tableLayoutFv.Dock = DockStyle.Fill;
            tableLayoutFv.Location = new Point(0, 0);
            tableLayoutFv.Margin = new Padding(0);
            tableLayoutFv.Name = "tableLayoutFv";
            tableLayoutFv.RowCount = 2;
            tableLayoutFv.RowStyles.Add(new RowStyle(SizeType.Absolute, 26F));
            tableLayoutFv.RowStyles.Add(new RowStyle(SizeType.Percent, 100F));
            tableLayoutFv.Size = new Size(592, 396);
            tableLayoutFv.TabIndex = 0;
            // 
            // panelTogglesFv
            // 
            panelTogglesFv.Controls.Add(checkBoxAbsoluteSpeedFv);
            panelTogglesFv.Controls.Add(checkBoxRemoveStaticFv);
            panelTogglesFv.Dock = DockStyle.Fill;
            panelTogglesFv.Location = new Point(0, 0);
            panelTogglesFv.Margin = new Padding(0);
            panelTogglesFv.Name = "panelTogglesFv";
            panelTogglesFv.Size = new Size(592, 26);
            panelTogglesFv.TabIndex = 0;
            panelTogglesFv.WrapContents = false;
            // 
            // checkBoxAbsoluteSpeedFv
            // 
            checkBoxAbsoluteSpeedFv.AutoSize = true;
            checkBoxAbsoluteSpeedFv.Location = new Point(6, 4);
            checkBoxAbsoluteSpeedFv.Margin = new Padding(6, 4, 3, 0);
            checkBoxAbsoluteSpeedFv.Name = "checkBoxAbsoluteSpeedFv";
            checkBoxAbsoluteSpeedFv.Size = new Size(107, 19);
            checkBoxAbsoluteSpeedFv.TabIndex = 0;
            checkBoxAbsoluteSpeedFv.Text = "Absolute speed";
            toolTip.SetToolTip(checkBoxAbsoluteSpeedFv, "Show compression and rebound at positive speed");
            checkBoxAbsoluteSpeedFv.UseVisualStyleBackColor = true;
            checkBoxAbsoluteSpeedFv.CheckedChanged += checkBoxAbsoluteSpeed_CheckedChanged;
            // 
            // checkBoxRemoveStaticFv
            // 
            checkBoxRemoveStaticFv.AutoSize = true;
            checkBoxRemoveStaticFv.Location = new Point(128, 4);
            checkBoxRemoveStaticFv.Margin = new Padding(12, 4, 3, 0);
            checkBoxRemoveStaticFv.Name = "checkBoxRemoveStaticFv";
            checkBoxRemoveStaticFv.Size = new Size(130, 19);
            checkBoxRemoveStaticFv.TabIndex = 1;
            checkBoxRemoveStaticFv.Text = "Remove static force";
            toolTip.SetToolTip(checkBoxRemoveStaticFv, "Show the damping force only, without the preload and the gas spring");
            checkBoxRemoveStaticFv.UseVisualStyleBackColor = true;
            checkBoxRemoveStaticFv.CheckedChanged += checkBoxRemoveStatic_CheckedChanged;
            // 
            // plotFv
            // 
            plotFv.BackColor = Color.White;
            plotFv.Dock = DockStyle.Fill;
            plotFv.Location = new Point(0, 26);
            plotFv.Name = "plotFv";
            plotFv.Size = new Size(592, 370);
            plotFv.TabIndex = 1;
            // 
            // pagePeak
            // 
            pagePeak.Controls.Add(tableLayoutPk);
            pagePeak.Location = new Point(4, 24);
            pagePeak.Name = "pagePeak";
            pagePeak.Size = new Size(592, 396);
            pagePeak.TabIndex = 3;
            pagePeak.Text = "Peak";
            pagePeak.ToolTipText = "Force at peak speed for each run";
            pagePeak.UseVisualStyleBackColor = true;
            // 
            // tableLayoutPk
            // 
            tableLayoutPk.ColumnCount = 1;
            tableLayoutPk.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 100F));
            tableLayoutPk.Controls.Add(panelTogglesPk, 0, 0);
            tableLayoutPk.Controls.Add(plotPeak, 0, 1);
            tableLayoutPk.Dock = DockStyle.Fill;
            tableLayoutPk.Location = new Point(0, 0);
            tableLayoutPk.Margin = new Padding(0);
            tableLayoutPk.Name = "tableLayoutPk";
            tableLayoutPk.RowCount = 2;
            tableLayoutPk.RowStyles.Add(new RowStyle(SizeType.Absolute, 26F));
            tableLayoutPk.RowStyles.Add(new RowStyle(SizeType.Percent, 100F));
            tableLayoutPk.Size = new Size(592, 396);
            tableLayoutPk.TabIndex = 0;
            // 
            // panelTogglesPk
            // 
            panelTogglesPk.Controls.Add(checkBoxAbsoluteSpeedPk);
            panelTogglesPk.Controls.Add(checkBoxRemoveStaticPk);
            panelTogglesPk.Dock = DockStyle.Fill;
            panelTogglesPk.Location = new Point(0, 0);
            panelTogglesPk.Margin = new Padding(0);
            panelTogglesPk.Name = "panelTogglesPk";
            panelTogglesPk.Size = new Size(592, 26);
            panelTogglesPk.TabIndex = 0;
            panelTogglesPk.WrapContents = false;
            // 
            // checkBoxAbsoluteSpeedPk
            // 
            checkBoxAbsoluteSpeedPk.AutoSize = true;
            checkBoxAbsoluteSpeedPk.Location = new Point(6, 4);
            checkBoxAbsoluteSpeedPk.Margin = new Padding(6, 4, 3, 0);
            checkBoxAbsoluteSpeedPk.Name = "checkBoxAbsoluteSpeedPk";
            checkBoxAbsoluteSpeedPk.Size = new Size(107, 19);
            checkBoxAbsoluteSpeedPk.TabIndex = 0;
            checkBoxAbsoluteSpeedPk.Text = "Absolute speed";
            toolTip.SetToolTip(checkBoxAbsoluteSpeedPk, "Show compression and rebound at positive speed");
            checkBoxAbsoluteSpeedPk.UseVisualStyleBackColor = true;
            checkBoxAbsoluteSpeedPk.CheckedChanged += checkBoxAbsoluteSpeed_CheckedChanged;
            // 
            // checkBoxRemoveStaticPk
            // 
            checkBoxRemoveStaticPk.AutoSize = true;
            checkBoxRemoveStaticPk.Location = new Point(128, 4);
            checkBoxRemoveStaticPk.Margin = new Padding(12, 4, 3, 0);
            checkBoxRemoveStaticPk.Name = "checkBoxRemoveStaticPk";
            checkBoxRemoveStaticPk.Size = new Size(130, 19);
            checkBoxRemoveStaticPk.TabIndex = 1;
            checkBoxRemoveStaticPk.Text = "Remove static force";
            toolTip.SetToolTip(checkBoxRemoveStaticPk, "Show the damping force only, without the preload and the gas spring");
            checkBoxRemoveStaticPk.UseVisualStyleBackColor = true;
            checkBoxRemoveStaticPk.CheckedChanged += checkBoxRemoveStatic_CheckedChanged;
            // 
            // plotPeak
            // 
            plotPeak.BackColor = Color.White;
            plotPeak.Dock = DockStyle.Fill;
            plotPeak.Location = new Point(0, 26);
            plotPeak.Name = "plotPeak";
            plotPeak.Size = new Size(592, 370);
            plotPeak.TabIndex = 1;
            // 
            // pageTime
            // 
            pageTime.Controls.Add(tableLayoutTime);
            pageTime.Location = new Point(4, 24);
            pageTime.Name = "pageTime";
            pageTime.Size = new Size(592, 396);
            pageTime.TabIndex = 4;
            pageTime.Text = "Time";
            pageTime.ToolTipText = "The first shown run over time";
            pageTime.UseVisualStyleBackColor = true;
            // 
            // tableLayoutTime
            // 
            tableLayoutTime.ColumnCount = 1;
            tableLayoutTime.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 100F));
            tableLayoutTime.Controls.Add(plotTimeF, 0, 0);
            tableLayoutTime.Controls.Add(plotTimeX, 0, 1);
            tableLayoutTime.Controls.Add(plotTimeV, 0, 2);
            tableLayoutTime.Dock = DockStyle.Fill;
            tableLayoutTime.Location = new Point(0, 0);
            tableLayoutTime.Margin = new Padding(0);
            tableLayoutTime.Name = "tableLayoutTime";
            tableLayoutTime.RowCount = 3;
            tableLayoutTime.RowStyles.Add(new RowStyle(SizeType.Percent, 33.3333321F));
            tableLayoutTime.RowStyles.Add(new RowStyle(SizeType.Percent, 33.3333321F));
            tableLayoutTime.RowStyles.Add(new RowStyle(SizeType.Percent, 33.3333321F));
            tableLayoutTime.Size = new Size(592, 396);
            tableLayoutTime.TabIndex = 0;
            // 
            // plotTimeF
            // 
            plotTimeF.BackColor = Color.White;
            plotTimeF.Dock = DockStyle.Fill;
            plotTimeF.Location = new Point(3, 3);
            plotTimeF.Name = "plotTimeF";
            plotTimeF.Size = new Size(586, 125);
            plotTimeF.TabIndex = 0;
            // 
            // plotTimeX
            // 
            plotTimeX.BackColor = Color.White;
            plotTimeX.Dock = DockStyle.Fill;
            plotTimeX.Location = new Point(3, 134);
            plotTimeX.Name = "plotTimeX";
            plotTimeX.Size = new Size(586, 125);
            plotTimeX.TabIndex = 1;
            // 
            // plotTimeV
            // 
            plotTimeV.BackColor = Color.White;
            plotTimeV.Dock = DockStyle.Fill;
            plotTimeV.Location = new Point(3, 265);
            plotTimeV.Name = "plotTimeV";
            plotTimeV.Size = new Size(586, 128);
            plotTimeV.TabIndex = 2;
            // 
            // liveTimer
            // 
            liveTimer.Tick += liveTimer_Tick;
            // 
            // GraphPanel
            // 
            AutoScaleDimensions = new SizeF(96F, 96F);
            AutoScaleMode = AutoScaleMode.Dpi;
            Controls.Add(tabs);
            Name = "GraphPanel";
            Size = new Size(600, 450);
            tabs.ResumeLayout(false);
            pageLive.ResumeLayout(false);
            tableLayoutLive.ResumeLayout(false);
            pageForcePos.ResumeLayout(false);
            tableLayoutFx.ResumeLayout(false);
            panelTogglesFx.ResumeLayout(false);
            panelTogglesFx.PerformLayout();
            pageForceSpeed.ResumeLayout(false);
            tableLayoutFv.ResumeLayout(false);
            panelTogglesFv.ResumeLayout(false);
            panelTogglesFv.PerformLayout();
            pagePeak.ResumeLayout(false);
            tableLayoutPk.ResumeLayout(false);
            panelTogglesPk.ResumeLayout(false);
            panelTogglesPk.PerformLayout();
            pageTime.ResumeLayout(false);
            tableLayoutTime.ResumeLayout(false);
            ResumeLayout(false);
        }

        #endregion

        private TabControl tabs;
        private TabPage pageLive;
        private TableLayoutPanel tableLayoutLive;
        private Label labelStats;
        private PlotControl plotLiveF;
        private PlotControl plotLiveX;
        private TabPage pageForcePos;
        private TableLayoutPanel tableLayoutFx;
        private FlowLayoutPanel panelTogglesFx;
        private CheckBox checkBoxAbsoluteSpeedFx;
        private CheckBox checkBoxRemoveStaticFx;
        private PlotControl plotFx;
        private TabPage pageForceSpeed;
        private TableLayoutPanel tableLayoutFv;
        private FlowLayoutPanel panelTogglesFv;
        private CheckBox checkBoxAbsoluteSpeedFv;
        private CheckBox checkBoxRemoveStaticFv;
        private PlotControl plotFv;
        private TabPage pagePeak;
        private TableLayoutPanel tableLayoutPk;
        private FlowLayoutPanel panelTogglesPk;
        private CheckBox checkBoxAbsoluteSpeedPk;
        private CheckBox checkBoxRemoveStaticPk;
        private PlotControl plotPeak;
        private TabPage pageTime;
        private TableLayoutPanel tableLayoutTime;
        private PlotControl plotTimeF;
        private PlotControl plotTimeX;
        private PlotControl plotTimeV;
        private System.Windows.Forms.Timer liveTimer;
        private ToolTip toolTip;
    }
}
