#ifndef STATEMACHINELIB_H
#define STATEMACHINELIB_H

#if defined(ARDUINO) && ARDUINO >= 100
	#include "Arduino.h"
#elif defined(ARDUINO)
	#include "WProgram.h"
#else
	#include <stdint.h>
	#include <stddef.h>
#endif

class StateMachine
{
	typedef bool(*StateMachineCondition)();
	typedef void(*StateMachineAction)();

	typedef struct {
		StateMachineAction OnEntering;
		StateMachineAction OnLeaving;
	} State;

	typedef struct {
		uint8_t InputState;
		uint8_t OutputState;

		StateMachineCondition Condition;
		StateMachineAction Action;
	} Transition;

public:
	// Allocates room for numStates states and numTransitions transitions.
	// States and transitions are identified by their index (0 .. n-1).
	StateMachine(uint8_t numStates, uint8_t numTransitions);
	~StateMachine();

	// Configure the next free transition (internal counter). Returns its index,
	// or numTransitions if there is no free slot left.
	uint8_t AddTransition(uint8_t inputState, uint8_t outputState, StateMachineCondition condition);
	uint8_t AddTransition(uint8_t inputState, uint8_t outputState, StateMachineCondition condition, StateMachineAction action);

	// Configure a transition by index
	void SetTransition(uint8_t transition, uint8_t inputState, uint8_t outputState, StateMachineCondition condition);
	void SetTransition(uint8_t transition, uint8_t inputState, uint8_t outputState, StateMachineCondition condition, StateMachineAction action);

	// Disable a transition (it will never fire until it is set again)
	void RemoveTransition(uint8_t transition);

	// Callbacks run when the machine enters / leaves a state
	void SetOnEntering(uint8_t state, StateMachineAction action);
	void SetOnLeaving(uint8_t state, StateMachineAction action);
	void ClearOnEntering(uint8_t state);
	void ClearOnLeaving(uint8_t state);

	// Jump to a state, optionally running OnLeaving of the current state
	// and OnEntering of the new one
	void SetState(uint8_t state, bool launchLeaving, bool launchEntering);
	uint8_t GetState() const;

	// Check the transitions of the current state and fire the first one whose
	// condition is true. Call it frequently from loop(). Returns true if the
	// state changed.
	bool Update();

private:
	// Not copyable: the object owns its arrays
	StateMachine(const StateMachine&);
	StateMachine& operator=(const StateMachine&);

	State* _states;
	uint8_t _numStates;
	uint8_t _currentStateIndex;

	Transition* _transitions;
	uint8_t _numTransitions;
	uint8_t _currentTransitionIndex;

	void initVariables();
	bool changeState(uint8_t state, bool launchLeaving, bool launchEntering, StateMachineAction transitionAction);
};
#endif
