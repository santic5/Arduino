#include "StateMachineLib.h"

StateMachine::StateMachine(uint8_t numStates, uint8_t numTransitions)
{
	_states = new State[numStates];
	_transitions = new Transition[numTransitions];

	// If the allocation failed (possible on small AVR boards), behave as an
	// empty machine instead of writing to invalid memory
	_numStates = (_states != nullptr) ? numStates : 0;
	_numTransitions = (_transitions != nullptr) ? numTransitions : 0;

	initVariables();
}

StateMachine::~StateMachine()
{
	delete[] _states;
	delete[] _transitions;
}

uint8_t StateMachine::AddTransition(uint8_t inputState, uint8_t outputState, StateMachineCondition condition)
{
	return AddTransition(inputState, outputState, condition, nullptr);
}

uint8_t StateMachine::AddTransition(uint8_t inputState, uint8_t outputState, StateMachineCondition condition, StateMachineAction action)
{
	if (_currentTransitionIndex >= _numTransitions) return _numTransitions;

	SetTransition(_currentTransitionIndex, inputState, outputState, condition, action);

	return _currentTransitionIndex++;
}

void StateMachine::SetTransition(uint8_t transition, uint8_t inputState, uint8_t outputState, StateMachineCondition condition)
{
	SetTransition(transition, inputState, outputState, condition, nullptr);
}

void StateMachine::SetTransition(uint8_t transition, uint8_t inputState, uint8_t outputState, StateMachineCondition condition, StateMachineAction action)
{
	if (transition >= _numTransitions) return;

	_transitions[transition].InputState = inputState;
	_transitions[transition].OutputState = outputState;
	_transitions[transition].Condition = condition;
	_transitions[transition].Action = action;
}

void StateMachine::RemoveTransition(uint8_t transition)
{
	if (transition >= _numTransitions) return;

	_transitions[transition].Condition = nullptr;
}

void StateMachine::SetOnEntering(uint8_t state, StateMachineAction action)
{
	if (state >= _numStates) return;

	_states[state].OnEntering = action;
}

void StateMachine::SetOnLeaving(uint8_t state, StateMachineAction action)
{
	if (state >= _numStates) return;

	_states[state].OnLeaving = action;
}

void StateMachine::ClearOnEntering(uint8_t state)
{
	SetOnEntering(state, nullptr);
}

void StateMachine::ClearOnLeaving(uint8_t state)
{
	SetOnLeaving(state, nullptr);
}

void StateMachine::SetState(uint8_t state, bool launchLeaving, bool launchEntering)
{
	changeState(state, launchLeaving, launchEntering, nullptr);
}

uint8_t StateMachine::GetState() const
{
	return _currentStateIndex;
}

bool StateMachine::Update()
{
	for (uint8_t transitionIndex = 0; transitionIndex < _numTransitions; transitionIndex++)
	{
		const Transition& transition = _transitions[transitionIndex];

		if (transition.InputState == _currentStateIndex
			&& transition.Condition != nullptr
			&& transition.Condition())
		{
			if (changeState(transition.OutputState, true, true, transition.Action)) return true;
		}
	}
	return false;
}

// Order: OnLeaving(old) -> transition action -> state changes -> OnEntering(new).
// GetState() returns the new state inside OnEntering.
// Returns false (and does nothing) if the state does not exist.
bool StateMachine::changeState(uint8_t state, bool launchLeaving, bool launchEntering, StateMachineAction transitionAction)
{
	if (state >= _numStates) return false;

	if (launchLeaving && _states[_currentStateIndex].OnLeaving != nullptr) _states[_currentStateIndex].OnLeaving();
	if (transitionAction != nullptr) transitionAction();

	_currentStateIndex = state;

	if (launchEntering && _states[state].OnEntering != nullptr) _states[state].OnEntering();
	return true;
}

void StateMachine::initVariables()
{
	_currentStateIndex = 0;
	_currentTransitionIndex = 0;

	for (uint8_t stateIndex = 0; stateIndex < _numStates; stateIndex++)
	{
		_states[stateIndex].OnEntering = nullptr;
		_states[stateIndex].OnLeaving = nullptr;
	}

	for (uint8_t transitionIndex = 0; transitionIndex < _numTransitions; transitionIndex++)
	{
		_transitions[transitionIndex].InputState = 0;
		_transitions[transitionIndex].OutputState = 0;
		_transitions[transitionIndex].Condition = nullptr;
		_transitions[transitionIndex].Action = nullptr;
	}
}
