import "../script/milotic_ext.asm" as ui
import "./bench_hydro.hydro" as hydro

export sapphire_echo, function
export hydro_echo, function
alias hydro_echo = hydro.echo
export sapphire_increment, function
export hydro_increment, function
alias hydro_increment = hydro.increment

region text, alloc, exec, align=16
sapphire_echo:
    do
        let ev @ abi.arg1, size @ abi.arg2, value @ abi.arg3, tmp @ abi.t0
        value := size
        tmp = mem64[ev + ui.MiloticEvent.text_ptr]
        mem64[value + ui.MiloticValue.text] = tmp
        tmp:32 = mem32[ev + ui.MiloticEvent.text_len]
        mem64[value + ui.MiloticValue.len] = tmp
        addr @ev, echo_name
        size = 4
        tail_invoke ui.th_state_set
    end

sapphire_increment:
    do
        let name @ abi.arg1, size @ abi.arg2, value @ abi.arg3, tmp @ abi.t0
        value := size
        tmp:32 = mem32[value + ui.MiloticValue.number]
        tmp += 1
        mem32[value + ui.MiloticValue.number] = tmp:32
        addr @name, count_name
        size = 5
        tail_invoke ui.th_state_set
    end

    emit hydro.text
    emit ui.text
    emit hydro.rodata
count_name:
    byte "count"
echo_name:
    byte "echo"
end
