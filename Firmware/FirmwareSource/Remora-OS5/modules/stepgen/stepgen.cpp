#include "stepgen.h"

// makePulses() counts these down to zero; 0 would leave STEP high forever.
static_assert(STEP_LEN_TICKS >= 1, "STEP_LEN_TICKS must be at least 1");
static_assert(STEP_SPACE_TICKS >= 1, "STEP_SPACE_TICKS must be at least 1");
static_assert(DIR_SETUP_TICKS >= 1, "DIR_SETUP_TICKS must be at least 1");


/***********************************************************************
                MODULE CONFIGURATION AND CREATION FROM JSON     
************************************************************************/

void createStepgen()
{
    const char* comment = module["Comment"];
    printf("\n%s\n",comment);

    int joint = module["Joint Number"];
    const char* step = module["Step Pin"];
    const char* dir = module["Direction Pin"];

    // configure pointers to data source and feedback location
    ptrJointFreqCmd[joint] = &rxData.jointFreqCmd[joint];
    ptrJointFeedback[joint] = &txData.jointFeedback[joint];
    ptrJointEnable = &rxData.jointEnable;

    // create the step generator, register it in the thread
    Module* stepgen = new Stepgen(base_freq, joint, step, dir, STEPBIT, *ptrJointFreqCmd[joint], *ptrJointFeedback[joint], *ptrJointEnable);
    baseThread->registerModule(stepgen);
    baseThread->registerModulePost(stepgen);
}


/***********************************************************************
                METHOD DEFINITIONS
************************************************************************/

Stepgen::Stepgen(int32_t threadFreq, int jointNumber, std::string step, std::string direction, int stepBit, volatile int32_t &ptrFrequencyCommand, volatile int32_t &ptrFeedback, volatile uint8_t &ptrJointEnable) :
	jointNumber(jointNumber),
	step(step),
	direction(direction),
	stepBit(stepBit),
	ptrFrequencyCommand(&ptrFrequencyCommand),
	ptrFeedback(&ptrFeedback),
	ptrJointEnable(&ptrJointEnable)
{
	this->stepPin = new Pin(this->step, OUTPUT);
	this->directionPin = new Pin(this->direction, OUTPUT);
	this->DDSaccumulator = 0;
    this->rawCount = 0;
	this->frequencyScale = (float)(1 << this->stepBit) / (float)threadFreq;
	this->mask = 1 << this->jointNumber;
	this->isEnabled = false;
	this->isForward = false;
    this->lastDir = !this->isForward;
	this->isStepping = false;
	this->stepPending = false;
	this->highTicks = 0;
	this->holdoffTicks = 0;
}


void Stepgen::update()
{
	// Use the standard Module interface to run makePulses()
	this->makePulses();
}

void Stepgen::updatePost()
{
	// Intentionally empty. STEP used to be cleared here, a few hundred CPU cycles
	// after it was raised in update(), giving ~1-2us pulses that depended on clock
	// speed and module count. Pulses are now timed in base periods in makePulses().
}

void Stepgen::slowUpdate()
{
	return;
}

void Stepgen::makePulses()
{
	this->isEnabled = ((*(this->ptrJointEnable) & this->mask) != 0);

	if (!this->isEnabled)
	{
		this->stopPulses();
		this->stepPending = false;
		this->highTicks = 0;
		this->holdoffTicks = 0;
		return;
	}

	// --- Pulse timers, counted in whole base-thread periods ---
	if (this->holdoffTicks) --this->holdoffTicks;
	if (this->highTicks && --this->highTicks == 0)
	{
		this->stopPulses();										// end of the step pulse
		if (this->holdoffTicks < STEP_SPACE_TICKS) this->holdoffTicks = STEP_SPACE_TICKS;
	}

	// --- DDS: always accumulate so the output rate tracks the command ---
	this->frequencyCommand = *(this->ptrFrequencyCommand);
	this->DDSaddValue = this->frequencyCommand * this->frequencyScale;
	int32_t stepNow = this->DDSaccumulator;
	this->DDSaccumulator += this->DDSaddValue;
	stepNow ^= this->DDSaccumulator;
	stepNow &= (1L << this->stepBit);
	if (stepNow) this->stepPending = true;

	// A zero command keeps the last direction. LinuxCNC sends zero whenever the
	// joint is inside its deadband, and treating that as a reversal would flip
	// DIR, drop a pending step and add hold-off for no reason.
	if (this->DDSaddValue > 0) this->isForward = true;
	else if (this->DDSaddValue < 0) this->isForward = false;

	// --- Direction change: only with STEP low and hold time elapsed, then setup time ---
	if (this->lastDir != this->isForward)
	{
		this->stepPending = false;		// drop it; feedback is the real step count, so LinuxCNC corrects
		if (!this->isStepping && this->holdoffTicks == 0)
		{
			this->lastDir = this->isForward;
			this->directionPin->set(this->isForward);
			if (this->holdoffTicks < DIR_SETUP_TICKS) this->holdoffTicks = DIR_SETUP_TICKS;
		}
		return;
	}

	// --- Emit a step if one is due and timing allows ---
	if (this->stepPending && !this->isStepping && this->holdoffTicks == 0)
	{
		this->stepPending = false;
		this->stepPin->set(true);
		this->isStepping = true;
		this->highTicks = STEP_LEN_TICKS;
		if (this->isForward) this->rawCount++; else this->rawCount--;
		*(this->ptrFeedback) = this->rawCount;					// feedback = steps actually output
	}
}


void Stepgen::stopPulses()
{
	this->stepPin->set(false);	// Reset step pin
	this->isStepping = false;
}


void Stepgen::setEnabled(bool state)
{
	this->isEnabled = state;
}